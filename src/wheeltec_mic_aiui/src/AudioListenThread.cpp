#include "AudioListenThread.h"
#include <unistd.h>
#include <cstring>

#define AIUI_SLEEP(x) usleep(x * 1000);

using namespace aiui_v2;

AudioListenThread::AudioListenThread(IAIUIAgent* agent)
:mAIUIAgent(agent),bufferSize(4000),mRun(true),
audioBuffer(new char[bufferSize]),thread_created(false)
{
	mAudioProvider = std::make_unique<AudioProvider>();
}

AudioListenThread::~AudioListenThread( )
{
	stopRun();
}

void AudioListenThread::stopRun()
{
	if (thread_created) {
	mRun = false;
    if (thread_.joinable()) {
        thread_.join();
    }
	thread_created = false;
	}
}

void AudioListenThread::enablePreprocessor(float target_rms, float max_gain,
                                           float noise_gate_rms, float attack,
                                           float release)
{
    mAudioPreprocessor = std::make_unique<AudioPreprocessor>();
    mAudioPreprocessor->configure(target_rms, max_gain, noise_gate_rms,
                                  attack, release);
}

bool AudioListenThread::run()
{
	if (thread_created == false) {
		thread_ = std::thread(&AudioListenThread::threadProc, this);
		thread_created = true;
		return true;
	}
	return false;
}

bool AudioListenThread::threadLoop()
{
	if (!mRun) {
        return false;
    }

	const char* rawBuffer = mAudioProvider->startRecord();
	if (rawBuffer == nullptr) {
		return mRun;
	}

	// 拷贝到自有缓冲区，避免覆盖 AudioProvider 内部缓冲区，并支持预处理。
	std::memcpy(audioBuffer.get(), rawBuffer, bufferSize);

	if (mAudioPreprocessor) {
		mAudioPreprocessor->process(audioBuffer.get(), bufferSize);
	}

	AIUIBuffer frameData = aiui_create_buffer_from_data(audioBuffer.get(), bufferSize);

	IAIUIMessage * writeMsg = IAIUIMessage::create(AIUIConstant::CMD_WRITE,
			0,0, "data_type=audio,sample_rate=16000", frameData);
	if (NULL != mAIUIAgent)
	{
		mAIUIAgent->sendMessage(writeMsg);
		std::cout << "录音中......" << std::endl;
		//std::cout << "write audio data." << std::endl;

	}

	AIUI_SLEEP(120);
	return mRun;
}

void AudioListenThread::threadProc() {
    while (mRun) {
        if (!threadLoop()) {
            break;
        }
    }
}
