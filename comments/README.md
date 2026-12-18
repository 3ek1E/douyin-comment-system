# 模拟抖音评论系统

使用 C11 实现的命令行课程设计。每条主评论是一棵多叉树的根，主评论数组组成森林。程序启动时评论列表为空，数据保存在本次运行的内存中。

## 编译与运行

在 Windows PowerShell 中进入本目录。已有 GCC 时可执行以下命令，也可以直接运行随项目提供的 Windows 可执行文件。

```powershell
gcc -std=c11 -Wall -Wextra -Wpedantic -finput-charset=UTF-8 -fexec-charset=UTF-8 comment_system.c -o comment_system.exe
.\comment_system.exe
```

在 Linux 或 macOS 的 UTF-8 终端中可使用 `cc -std=c11 -Wall -Wextra -Wpedantic comment_system.c -o comment_system`，然后运行 `./comment_system`。

## 十个阶段对应的实现

| 阶段 | 实现 |
| --- | --- |
| 1. 项目搭建 | C 源文件、标准库和输入长度、回复深度等常量 |
| 2. 数据结构 | 评论节点、父指针、动态子数组和根节点数组 |
| 3. 基本操作 | 初始化、新建主评论、按父评论 ID 添加回复和动态扩容 |
| 4. 树遍历 | 前序遍历缩进显示，后序遍历释放节点 |
| 5. 查找 | 按 ID 深度优先查找，按作者全名精确匹配 |
| 6. 删除 | 摘除指定节点，再释放整棵子树 |
| 7. 统计与辅助功能 | 点赞、主评论数、总评论数、平均回复数、最大回复深度、输入校验 |
| 8. 菜单 | 主菜单与查找子菜单 |
| 9. 主程序 | 菜单循环、命令分派、正常退出和输入结束时的内存清理 |
| 10. 测试 | 用自动测试从菜单入口验证功能和边界情况 |

主评论深度为 0。允许第 1 至第 3 层回复，第 4 层会被拒绝。统计中的平均回复数为全部回复数除以主评论数，包含所有嵌套回复。评论内容和作者名的输入上限分别为 511 和 63 个 UTF-8 字节。

已定位父节点后，追加主评论或回复的摊还时间复杂度为 O(1)。按 ID 定位最坏为 O(n)。删除已定位的节点需要 O(s + m)，其中 s 是所在的根数组或同级子节点数组长度，m 是删除子树的节点数。摘除时保留其余评论原有的显示顺序。

## 自动测试

使用 Python 3 运行。Linux 或 macOS 上把最后一个参数换成 `./comment_system`。

```powershell
python test_comment_system.py .\comment_system.exe
```
