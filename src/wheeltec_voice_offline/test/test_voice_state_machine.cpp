#include <gtest/gtest.h>

#include "wheeltec_voice_offline/voice_state_machine.hpp"

namespace wvo = wheeltec_voice_offline;

TEST(VoiceStateMachine, WakeFromIdleEntersGreeting) {
  wvo::VoiceStateMachine sm;
  EXPECT_EQ(sm.state(), wvo::VoiceState::kIdle);
  EXPECT_TRUE(sm.OnWake());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kGreeting);
  EXPECT_FALSE(sm.OnWake());
}

TEST(VoiceStateMachine, GreetingDoneEntersListening) {
  wvo::VoiceStateMachine sm;
  EXPECT_FALSE(sm.OnGreetingDone());
  sm.OnWake();
  EXPECT_TRUE(sm.OnGreetingDone());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kListening);
  EXPECT_FALSE(sm.OnGreetingDone());
}

TEST(VoiceStateMachine, SpeechRequestedFromListeningAndGreeting) {
  wvo::VoiceStateMachine sm;
  EXPECT_FALSE(sm.OnSpeechRequested());
  sm.OnWake();
  EXPECT_TRUE(sm.OnSpeechRequested());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kSpeaking);
  EXPECT_TRUE(sm.OnSpeechDone());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kListening);
  sm.OnWake();  // no-op while listening
  EXPECT_TRUE(sm.OnSpeechRequested());
}

TEST(VoiceStateMachine, SleepFromAnyStateEntersIdle) {
  wvo::VoiceStateMachine sm;
  EXPECT_FALSE(sm.OnSleep());
  sm.OnWake();
  EXPECT_TRUE(sm.OnSleep());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kIdle);
  sm.OnWake();
  sm.OnGreetingDone();
  sm.OnSpeechRequested();
  EXPECT_TRUE(sm.OnSleep());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kIdle);
}

TEST(VoiceStateMachine, SpeechDoneIgnoredWhenNotSpeaking) {
  wvo::VoiceStateMachine sm;
  EXPECT_FALSE(sm.OnSpeechDone());
  sm.OnWake();
  EXPECT_FALSE(sm.OnSpeechDone());
  EXPECT_EQ(sm.state(), wvo::VoiceState::kGreeting);
}
