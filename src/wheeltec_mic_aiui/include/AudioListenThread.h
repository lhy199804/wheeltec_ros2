#ifndef SRC_TEST_ALSA_AUDIOLISTENTHREAD_H_
#define SRC_TEST_ALSA_AUDIOLISTENTHREAD

#include <string>
#include <iostream>
#include "aiui/AIUI_V2.h"
#include "../src/utils/file/FileUtil.h"
#include "AudioProvider.h"
#include "AudioPreprocessor.h"
#include <pthread.h>
#include <thread>
#include <memory>

using namespace aiui_v2;

class AudioListenThread
{
private:

	IAIUIAgent* mAIUIAgent;
	std::unique_ptr<AudioProvider> mAudioProvider;
	std::unique_ptr<AudioPreprocessor> mAudioPreprocessor;

	bool mRun;
	bool thread_created;
	const int bufferSize;
	std::unique_ptr<char[]> audioBuffer;

	thread thread_;

private:

	bool threadLoop();

	void threadProc();

public:
	AudioListenThread(IAIUIAgent* agent);

	~AudioListenThread();

	void stopRun();

	bool run();

	/**
	 * 启用并配置音频预处理。
	 */
	void enablePreprocessor(float target_rms, float max_gain,
	                        float noise_gate_rms, float attack, float release);
};

#endif