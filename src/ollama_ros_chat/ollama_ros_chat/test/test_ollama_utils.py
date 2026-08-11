from ollama_ros_chat.ollama_utils import truncate_chars


def test_short_text_unchanged():
    assert truncate_chars("你好，我是星刃V2", 100) == "你好，我是星刃V2"


def test_long_text_truncated_to_limit():
    result = truncate_chars("星刃V2机器人展示" * 20, 100)
    assert len(result) == 100


def test_exact_limit_unchanged():
    assert truncate_chars("x" * 100, 100) == "x" * 100


def test_max_chars_zero_returns_original():
    assert truncate_chars("任何内容", 0) == "任何内容"


def test_none_input_returns_none():
    assert truncate_chars(None, 100) is None
