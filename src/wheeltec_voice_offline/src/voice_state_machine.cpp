#include "wheeltec_voice_offline/voice_state_machine.hpp"

namespace wheeltec_voice_offline {

bool VoiceStateMachine::OnWake() {
  if (state_ != VoiceState::kIdle) {
    return false;
  }
  state_ = VoiceState::kGreeting;
  return true;
}

bool VoiceStateMachine::OnSleep() {
  if (state_ == VoiceState::kIdle) {
    return false;
  }
  state_ = VoiceState::kIdle;
  return true;
}

bool VoiceStateMachine::OnGreetingDone() {
  if (state_ != VoiceState::kGreeting) {
    return false;
  }
  state_ = VoiceState::kListening;
  return true;
}

bool VoiceStateMachine::OnSpeechRequested() {
  if (state_ != VoiceState::kListening && state_ != VoiceState::kGreeting) {
    return false;
  }
  state_ = VoiceState::kSpeaking;
  return true;
}

bool VoiceStateMachine::OnSpeechDone() {
  if (state_ != VoiceState::kSpeaking) {
    return false;
  }
  state_ = VoiceState::kListening;
  return true;
}

}  // namespace wheeltec_voice_offline
