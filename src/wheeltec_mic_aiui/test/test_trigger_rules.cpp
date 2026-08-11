#include <gtest/gtest.h>
#include "trigger_rules.h"

TEST(TriggerRules, MatchesExactPhrase) {
    EXPECT_TRUE(trigger_rules::containsAny("欢迎下领导", {"欢迎下领导"}));
}

TEST(TriggerRules, MatchesAnyOfPatterns) {
    EXPECT_TRUE(trigger_rules::containsAny("请开始表演", {"展示才艺", "开始表演"}));
}

TEST(TriggerRules, SubstringMatchWithinSentence) {
    EXPECT_TRUE(trigger_rules::containsAny("各位领导好，欢迎莅临指导", {"欢迎莅临"}));
}

TEST(TriggerRules, NoMatch) {
    EXPECT_FALSE(trigger_rules::containsAny("你们公司有什么产品", {"欢迎下领导", "开始表演"}));
}

TEST(TriggerRules, EmptyPatternsNeverMatch) {
    EXPECT_FALSE(trigger_rules::containsAny("你好", {}));
    EXPECT_FALSE(trigger_rules::containsAny("你好", {"", ""}));
}
