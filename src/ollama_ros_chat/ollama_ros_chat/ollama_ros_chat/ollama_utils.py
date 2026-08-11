"""LLM 对话服务的纯函数工具(无 rclpy 依赖,便于单测)。"""


def truncate_chars(text, max_chars):
    """将文本截断为最多 max_chars 个字符(按字符数,支持中文)。

    max_chars <= 0 或 text 为 None 时原样返回。
    """
    if text is None or max_chars <= 0:
        return text
    if len(text) <= max_chars:
        return text
    return text[:max_chars]
