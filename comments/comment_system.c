#include <errno.h>
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define MAX_CONTENT_LEN 512
#define MAX_AUTHOR_LEN 64
#define MAX_DEPTH 3
#define INIT_CHILDREN_CAPACITY 4

typedef struct CommentNode {
    int id;
    char content[MAX_CONTENT_LEN];
    char author[MAX_AUTHOR_LEN];
    time_t timestamp;
    int likeCount;
    struct CommentNode *parent;
    struct CommentNode **children;
    size_t childCount;
    size_t childCapacity;
    int depth;
} CommentNode;

typedef struct {
    CommentNode **rootComments;
    size_t rootCount;
    size_t rootCapacity;
    int nextId;
} CommentSystem;

static void initCommentSystem(CommentSystem *system)
{
    *system = (CommentSystem){.nextId = 1};
}

static CommentNode *createCommentNode(int id, const char *content, const char *author)
{
    CommentNode *node = malloc(sizeof *node);
    if (node == NULL) {
        puts("内存分配失败，无法添加评论。");
        return NULL;
    }

    *node = (CommentNode){.id = id, .timestamp = time(NULL)};
    strcpy(node->content, content);
    strcpy(node->author, author);
    return node;
}

/* 根数组与子数组采用相同的倍增策略，追加操作的摊还复杂度为 O(1)。 */
static bool appendNode(CommentNode ***nodes, size_t *count, size_t *capacity,
                       CommentNode *node)
{
    if (*count == *capacity) {
        if (*capacity > SIZE_MAX / sizeof **nodes / 2) {
            puts("评论数量已达到容量上限。");
            return false;
        }
        size_t newCapacity = *capacity == 0 ? INIT_CHILDREN_CAPACITY : *capacity * 2;
        CommentNode **newNodes = realloc(*nodes, newCapacity * sizeof *newNodes);
        if (newNodes == NULL) {
            puts("内存扩展失败，无法添加评论。");
            return false;
        }
        *nodes = newNodes;
        *capacity = newCapacity;
    }
    (*nodes)[(*count)++] = node;
    return true;
}

static bool addRootComment(CommentSystem *system, CommentNode *comment)
{
    return appendNode(&system->rootComments, &system->rootCount,
                      &system->rootCapacity, comment);
}

static bool canReply(const CommentNode *parent)
{
    if (parent->depth >= MAX_DEPTH) {
        printf("已达到最大回复深度（%d 层），无法添加回复。\n", MAX_DEPTH);
        return false;
    }
    return true;
}

static bool addReply(CommentNode *parent, CommentNode *reply)
{
    if (!canReply(parent) || !appendNode(&parent->children, &parent->childCount,
                    &parent->childCapacity, reply)) {
        return false;
    }
    reply->parent = parent;
    reply->depth = parent->depth + 1;
    return true;
}

static void displayCommentLine(const CommentNode *node, int indent)
{
    char timestamp[32] = "未知";
    struct tm *localTime = localtime(&node->timestamp);
    if (localTime != NULL &&
        strftime(timestamp, sizeof timestamp, "%Y-%m-%d %H:%M:%S", localTime) == 0) {
        strcpy(timestamp, "未知");
    }
    printf("%*s[%s] %s (点赞: %d, ID: %d, 时间: %s)\n",
           indent * 2, "", node->author, node->content, node->likeCount,
           node->id, timestamp);
}

static void displayComment(const CommentNode *node, int indent)
{
    displayCommentLine(node, indent);
    for (size_t i = 0; i < node->childCount; ++i) {
        displayComment(node->children[i], indent + 1);
    }
}

static void displayAllComments(const CommentSystem *system)
{
    if (system->rootCount == 0) {
        puts("暂无评论！");
        return;
    }
    puts("\n========== 评论列表 ==========");
    for (size_t i = 0; i < system->rootCount; ++i) {
        displayComment(system->rootComments[i], 0);
    }
}

static void postOrderTraverse(CommentNode *node, void (*visit)(CommentNode *))
{
    for (size_t i = 0; i < node->childCount; ++i) {
        postOrderTraverse(node->children[i], visit);
    }
    visit(node);
}

static CommentNode *findCommentById(CommentNode *root, int id)
{
    if (root->id == id) {
        return root;
    }
    for (size_t i = 0; i < root->childCount; ++i) {
        CommentNode *found = findCommentById(root->children[i], id);
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

static CommentNode *findCommentInSystem(const CommentSystem *system, int id)
{
    for (size_t i = 0; i < system->rootCount; ++i) {
        CommentNode *found = findCommentById(system->rootComments[i], id);
        if (found != NULL) {
            return found;
        }
    }
    return NULL;
}

/* 边遍历边输出，匹配数量不受固定大小的结果数组限制。 */
static size_t findCommentsByAuthor(const CommentNode *root, const char *author)
{
    size_t count = 0;
    if (strcmp(root->author, author) == 0) {
        displayCommentLine(root, root->depth);
        ++count;
    }
    for (size_t i = 0; i < root->childCount; ++i) {
        count += findCommentsByAuthor(root->children[i], author);
    }
    return count;
}

static void freeCommentNode(CommentNode *node)
{
    free(node->children);
    free(node);
}

static void deleteComment(CommentNode *node)
{
    postOrderTraverse(node, freeCommentNode);
}

static void removeFromList(CommentNode **nodes, size_t *count, const CommentNode *target)
{
    for (size_t i = 0; i < *count; ++i) {
        if (nodes[i] == target) {
            /* 保留其余评论的显示顺序。 */
            --*count;
            memmove(&nodes[i], &nodes[i + 1], (*count - i) * sizeof *nodes);
            nodes[*count] = NULL;
            return;
        }
    }
}

static void removeFromParent(CommentNode *parent, const CommentNode *child)
{
    removeFromList(parent->children, &parent->childCount, child);
}

static void deleteCommentFromSystem(CommentSystem *system, CommentNode *target)
{
    int id = target->id;
    if (target->parent == NULL) {
        removeFromList(system->rootComments, &system->rootCount, target);
    } else {
        removeFromParent(target->parent, target);
    }
    /* 只在子树入口摘除一次，后序释放时不再移动子节点数组。 */
    deleteComment(target);
    printf("评论 %d 及其所有回复已删除！\n", id);
}

static size_t countAllComments(const CommentNode *root)
{
    size_t count = 1;
    for (size_t i = 0; i < root->childCount; ++i) {
        count += countAllComments(root->children[i]);
    }
    return count;
}

static size_t countTotalComments(const CommentSystem *system)
{
    size_t total = 0;
    for (size_t i = 0; i < system->rootCount; ++i) {
        total += countAllComments(system->rootComments[i]);
    }
    return total;
}

static int getTreeDepth(const CommentNode *root)
{
    int maxDepth = root->depth;
    for (size_t i = 0; i < root->childCount; ++i) {
        int childDepth = getTreeDepth(root->children[i]);
        if (childDepth > maxDepth) {
            maxDepth = childDepth;
        }
    }
    return maxDepth;
}

static void showStatistics(const CommentSystem *system)
{
    size_t total = countTotalComments(system);
    double average = 0.0;
    int maxDepth = 0;
    if (system->rootCount > 0) {
        average = (double)(total - system->rootCount) / (double)system->rootCount;
        for (size_t i = 0; i < system->rootCount; ++i) {
            int depth = getTreeDepth(system->rootComments[i]);
            if (depth > maxDepth) {
                maxDepth = depth;
            }
        }
    }
    puts("\n========== 统计信息 ==========");
    printf("主评论数量：%zu\n总评论数量：%zu\n", system->rootCount, total);
    printf("平均每主评论回复数：%.2f\n最大回复深度：%d\n", average, maxDepth);
}

static void likeComment(CommentNode *comment)
{
    if (comment->likeCount == INT_MAX) {
        puts("点赞数量已达到上限。");
        return;
    }
    ++comment->likeCount;
    printf("评论 %d 点赞成功！当前点赞数：%d\n", comment->id, comment->likeCount);
}

/* 读取整行，超长输入也会被读完，避免剩余内容进入下一次操作。 */
static bool readLine(const char *prompt, char *buffer, size_t capacity)
{
    fputs(prompt, stdout);
    fflush(stdout);
    size_t length = 0;
    bool valid = true;
    int ch;
    while ((ch = getchar()) != EOF && ch != '\n') {
        if (ch == '\r') {
            int next = getchar();
            if (next == '\n' || next == EOF) {
                break;
            }
            ungetc(next, stdin);
        }
        if (length == capacity - 1 || ch == '\0') {
            valid = false;
        } else {
            buffer[length++] = (char)ch;
        }
    }
    buffer[length] = '\0';
    if (ch == EOF && length == 0 && valid) {
        return false;
    }
    if (!valid) {
        printf("\n输入无效，最多可输入 %zu 字节。\n", capacity - 1);
    }
    return valid;
}

static bool readText(const char *prompt, char *text, size_t capacity)
{
    if (!readLine(prompt, text, capacity)) {
        return false;
    }
    if (text[strspn(text, " \t\v\f\r")] == '\0') {
        puts("输入不能为空。");
        return false;
    }
    return true;
}

static bool readNumber(const char *prompt, int minimum, int maximum, int *number)
{
    char line[64];
    if (!readLine(prompt, line, sizeof line)) {
        return false;
    }
    errno = 0;
    char *end;
    long value = strtol(line, &end, 10);
    if (end == line || errno == ERANGE || value < minimum || value > maximum ||
        end[strspn(end, " \t\v\f\r")] != '\0') {
        puts("请输入有效的整数选项或评论 ID。");
        return false;
    }
    *number = (int)value;
    return true;
}

static bool inputCommentInfo(char *content, char *author)
{
    return readText("请输入评论内容：", content, MAX_CONTENT_LEN) &&
           readText("请输入作者名称：", author, MAX_AUTHOR_LEN);
}

static CommentNode *selectComment(const CommentSystem *system, const char *prompt)
{
    int id;
    if (!readNumber(prompt, 1, INT_MAX, &id)) {
        return NULL;
    }
    CommentNode *node = findCommentInSystem(system, id);
    if (node == NULL) {
        printf("未找到 ID 为 %d 的评论！\n", id);
    }
    return node;
}

static void createAndAddComment(CommentSystem *system, CommentNode *parent)
{
    char content[MAX_CONTENT_LEN];
    char author[MAX_AUTHOR_LEN];
    if (parent != NULL && !canReply(parent)) {
        return;
    }
    if (system->nextId == 0) {
        puts("评论 ID 已达到上限。");
        return;
    }
    if (!inputCommentInfo(content, author)) {
        return;
    }
    CommentNode *node = createCommentNode(system->nextId, content, author);
    if (node == NULL) {
        return;
    }

    bool added = parent == NULL ? addRootComment(system, node) : addReply(parent, node);
    if (!added) {
        freeCommentNode(node);
        return;
    }
    system->nextId = system->nextId == INT_MAX ? 0 : system->nextId + 1;
    printf("%s添加成功！ID：%d\n", parent == NULL ? "主评论" : "回复", node->id);
}

static void showMainMenu(void)
{
    puts("\n========== 评论系统 =========="
         "\n1. 添加主评论"
         "\n2. 添加回复"
         "\n3. 显示所有评论"
         "\n4. 查找评论"
         "\n5. 删除评论"
         "\n6. 点赞评论"
         "\n7. 统计信息"
         "\n0. 退出程序"
         "\n==============================");
}

static void showSearchMenu(void)
{
    puts("\n========== 查找评论 =========="
         "\n1. 根据ID查找"
         "\n2. 根据作者查找"
         "\n0. 返回主菜单"
         "\n==============================");
}

static void runSearchMenu(const CommentSystem *system)
{
    while (!feof(stdin) && !ferror(stdin)) {
        showSearchMenu();
        int choice;
        if (!readNumber("请选择操作：", 0, 2, &choice)) {
            continue;
        }
        if (choice == 0) {
            return;
        }
        if (choice == 1) {
            CommentNode *node = selectComment(system, "请输入评论ID：");
            if (node != NULL) {
                puts("找到评论：");
                displayComment(node, 0);
            }
            continue;
        }

        char author[MAX_AUTHOR_LEN];
        if (readText("请输入作者名称：", author, sizeof author)) {
            printf("\n%s 的评论：\n", author);
            size_t count = 0;
            for (size_t i = 0; i < system->rootCount; ++i) {
                count += findCommentsByAuthor(system->rootComments[i], author);
            }
            printf("找到 %zu 条评论。\n", count);
        }
    }
}

int main(void)
{
#ifdef _WIN32
    UINT previousInputCP = GetConsoleCP();
    UINT previousOutputCP = GetConsoleOutputCP();
    if (previousInputCP != 0) {
        SetConsoleCP(CP_UTF8);
        SetConsoleOutputCP(CP_UTF8);
    }
#endif

    CommentSystem system;
    initCommentSystem(&system);
    puts("欢迎使用评论系统！");
    while (!feof(stdin) && !ferror(stdin)) {
        showMainMenu();
        int choice;
        if (!readNumber("请选择操作：", 0, 7, &choice)) {
            continue;
        }
        if (choice == 0) {
            break;
        }

        CommentNode *target;
        switch (choice) {
            case 1:
                createAndAddComment(&system, NULL);
                break;
            case 2:
                target = selectComment(&system, "请输入父评论ID：");
                if (target != NULL) {
                    createAndAddComment(&system, target);
                }
                break;
            case 3:
                displayAllComments(&system);
                break;
            case 4:
                runSearchMenu(&system);
                break;
            case 5:
                target = selectComment(&system, "请输入要删除的评论ID：");
                if (target != NULL) {
                    deleteCommentFromSystem(&system, target);
                }
                break;
            case 6:
                target = selectComment(&system, "请输入要点赞的评论ID：");
                if (target != NULL) {
                    likeComment(target);
                }
                break;
            case 7:
                showStatistics(&system);
                break;
        }
    }

    for (size_t i = 0; i < system.rootCount; ++i) {
        deleteComment(system.rootComments[i]);
    }
    free(system.rootComments);
    puts("\n感谢使用，再见！");
    fflush(stdout);

#ifdef _WIN32
    if (previousInputCP != 0) {
        SetConsoleCP(previousInputCP);
        SetConsoleOutputCP(previousOutputCP);
    }
#endif
    return ferror(stdin) ? EXIT_FAILURE : EXIT_SUCCESS;
}
