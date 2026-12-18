"""以 UTF-8 输入驱动实际程序。运行时传入编译后的程序路径。"""

import subprocess
import sys
import unittest
from pathlib import Path


class CommentSystemTests(unittest.TestCase):
    def run_menu(self, *lines, newline="\n"):
        result = subprocess.run(
            [str(executable)],
            input=(newline.join(lines) + newline).encode("utf-8"),
            capture_output=True,
            check=True,
            timeout=10,
        )
        self.assertEqual(result.stderr, b"")
        return result.stdout.decode("utf-8").replace("\r\n", "\n")

    def test_comment_tree_and_search(self):
        output = self.run_menu(
            "1", "第一条评论", "小明",
            "2", "1", "一级回复", "小红",
            "2", "2", "二级回复", "小明",
            "2", "3", "三级回复", "小红",
            "2", "4",
            "1", "第二条评论", "小张",
            "6", "3", "3", "7",
            "4", "1", "3", "1", "99", "2", "小明", "2", "小", "0",
            "0",
        )
        self.assertRegex(
            output,
            r"\[小明\] 第一条评论[^\n]*\n"
            r"  \[小红\] 一级回复[^\n]*\n"
            r"    \[小明\] 二级回复 \(点赞: 1, ID: 3[^\n]*\n"
            r"      \[小红\] 三级回复[^\n]*\n"
            r"\[小张\] 第二条评论",
        )
        self.assertIn("已达到最大回复深度（3 层）", output)
        self.assertIn("主评论添加成功！ID：5", output)
        self.assertIn("主评论数量：2\n总评论数量：5\n平均每主评论回复数：1.50\n最大回复深度：3", output)
        self.assertIn("找到评论：\n[小明] 二级回复", output)
        self.assertIn("未找到 ID 为 99 的评论", output)
        author_results = output.split("小明 的评论：\n")[1].split("找到 2 条评论。")[0]
        self.assertNotIn("小红", author_results)
        self.assertIn("小 的评论：\n找到 0 条评论。", output)

    def test_cascade_deletion_preserves_other_comments(self):
        output = self.run_menu(
            "1", "主评论", "甲", "1", "独立主评论", "乙",
            "2", "1", "中间回复", "丙", "2", "3", "子回复", "丁",
            "2", "1", "叶回复", "戊",
            "5", "5", "7", "5", "3", "7", "5", "1", "3", "7",
            "4", "1", "4", "0",
            "5", "2", "7", "3", "0",
        )
        for node_id in (5, 3, 1, 2):
            self.assertIn(f"评论 {node_id} 及其所有回复已删除", output)
        for root_count, total in ((2, 4), (2, 2), (1, 1), (0, 0)):
            self.assertIn(f"主评论数量：{root_count}\n总评论数量：{total}", output)
        self.assertIn("[乙] 独立主评论", output)
        self.assertIn("未找到 ID 为 4 的评论", output)
        self.assertIn("暂无评论", output)

    def test_invalid_input_and_eof(self):
        output = self.run_menu(
            "abc", "9999999999999999999999", "1 尾随内容", "3", "7", "5", "1",
            "6", "1", "2", "0", "1", "   ", "1", "长" * 171,
            "1", "有效评论", "甲" * 22,
            "1", "a" * 511, "甲" * 21, "3", "4", "2",
            newline="\r\n",
        )
        self.assertIn("请输入有效的整数选项或评论 ID", output)
        self.assertIn("输入不能为空", output)
        self.assertIn("最多可输入 511 字节", output)
        self.assertIn("最多可输入 63 字节", output)
        self.assertIn(f"[{'甲' * 21}] {'a' * 511}", output)
        self.assertIn("主评论添加成功！ID：1", output)
        self.assertIn("感谢使用，再见", output)

    def test_dynamic_capacity_and_all_author_matches(self):
        commands = ["1", "主评论", "作者"]
        for index in range(110):
            commands.extend(("2", "1", f"回复 {index}", "作者"))
        for index in range(6):
            commands.extend(("1", f"其他主评论 {index}", "另一个作者"))
        output = self.run_menu(*commands, "4", "2", "作者", "0", "7", "0")
        self.assertIn("找到 111 条评论。", output)
        self.assertIn("主评论数量：7\n总评论数量：117", output)
        self.assertIn("  [作者] 回复 109 ", output)


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("用法：python test_comment_system.py <程序路径>")
    executable = Path(sys.argv.pop()).resolve(strict=True)
    unittest.main(verbosity=2)
