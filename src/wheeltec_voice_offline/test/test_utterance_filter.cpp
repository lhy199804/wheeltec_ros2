#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "wheeltec_voice_offline/utterance_filter.hpp"

namespace wvo = wheeltec_voice_offline;

namespace {
const std::vector<std::string> kWakeWords{"小微小微", "小薇小薇", "小V小V", "小v小v",
                                          "你好小微", "你好小薇", "小星小星"};
}

TEST(UtteranceFilter, RemovesWakeWordAndPunctuation) {
  EXPECT_EQ(wvo::NormalizeUtterance("小微小微，打开灯。", kWakeWords), "打开灯");
}

TEST(UtteranceFilter, RemovesInnerWakeWord) {
  EXPECT_EQ(wvo::NormalizeUtterance("嗯 小微小微 播放音乐", kWakeWords), "嗯播放音乐");
}

TEST(UtteranceFilter, KeepsDigitsEnglishAndCjk) {
  EXPECT_EQ(wvo::NormalizeUtterance("播放 3 首歌！", kWakeWords), "播放3首歌");
  EXPECT_EQ(wvo::NormalizeUtterance("你好, hello world?", kWakeWords), "你好helloworld");
}

TEST(UtteranceFilter, WakeWordOnlyCases) {
  EXPECT_TRUE(wvo::IsWakeWordOnly("小微小微。", kWakeWords));
  EXPECT_TRUE(wvo::IsWakeWordOnly(" 你好小薇！ ", kWakeWords));
  EXPECT_FALSE(wvo::IsWakeWordOnly("小微小微打开灯", kWakeWords));
  EXPECT_FALSE(wvo::IsWakeWordOnly("今天天气怎么样", kWakeWords));
}

TEST(UtteranceFilter, EmptyInput) {
  EXPECT_TRUE(wvo::NormalizeUtterance("", kWakeWords).empty());
  EXPECT_TRUE(wvo::IsWakeWordOnly("", kWakeWords));
  EXPECT_TRUE(wvo::IsWakeWordOnly("，。！？", kWakeWords));
}

TEST(UtteranceFilter, KeepsFullwidthDigits) {
  // U+FF13 FULLWIDTH DIGIT THREE must be treated as content, not punctuation.
  EXPECT_EQ(wvo::NormalizeUtterance("播放３首歌", {}), "播放３首歌");
}

TEST(UtteranceFilter, MalformedUtf8Dropped) {
  // Lone continuation byte -> U+FFFD, which must not count as content.
  EXPECT_TRUE(wvo::NormalizeUtterance(std::string("\x80", 1), {}).empty());
  // Truncated 3-byte sequence -> U+FFFD, so a wake-word-only check stays true.
  EXPECT_TRUE(wvo::IsWakeWordOnly(std::string("\xE4\xB8", 2), {}));
}
