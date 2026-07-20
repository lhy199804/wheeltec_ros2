/*************************
 * 在线语音合成命令行工具
 * 基于 SparkChain SDK，供 tts_gui.py 调用
 * 用法: online_tts_cli --text <文本> --voice <发音人> --speed <0-100> --volume <0-100>
 *                     --output <wav路径> --appid <APPID> --apikey <APIKEY> --apisecret <APISECRET>
 * ***********************/
#include <iostream>
#include <string>
#include <atomic>
#include <fstream>
#include <vector>
#include <cstring>
#include <cstdint>
#include <unistd.h>
#include "../../include/sparkchain.h"
#include "../../include/sc_tts.h"

using namespace SparkChain;
using namespace std;

// ─── 全局状态 ───────────────────────────────────────────
static atomic_bool finish(false);
static FILE * file = nullptr;
static long pcmDataSize = 0;
static string g_audioPath;

const int SAMPLE_RATE = 16000;
const int CHANNELS = 1;
const int BITS_PER_SAMPLE = 16;

// ─── WAV 文件头 ─────────────────────────────────────────
void writeWavHeader(FILE* f, long dataSize) {
    if (f == nullptr) return;
    fwrite("RIFF", 1, 4, f);
    uint32_t fileSize = 36 + dataSize;
    fwrite(&fileSize, 4, 1, f);
    fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f);
    uint32_t fmtSize = 16;
    fwrite(&fmtSize, 4, 1, f);
    uint16_t audioFormat = 1;
    fwrite(&audioFormat, 2, 1, f);
    uint16_t numChannels = CHANNELS;
    fwrite(&numChannels, 2, 1, f);
    uint32_t sampleRate = SAMPLE_RATE;
    fwrite(&sampleRate, 4, 1, f);
    uint32_t byteRate = SAMPLE_RATE * CHANNELS * BITS_PER_SAMPLE / 8;
    fwrite(&byteRate, 4, 1, f);
    uint16_t blockAlign = CHANNELS * BITS_PER_SAMPLE / 8;
    fwrite(&blockAlign, 2, 1, f);
    uint16_t bitsPerSample = BITS_PER_SAMPLE;
    fwrite(&bitsPerSample, 2, 1, f);
    fwrite("data", 1, 4, f);
    uint32_t dataChunkSize = dataSize;
    fwrite(&dataChunkSize, 4, 1, f);
}

void updateWavHeader(FILE* f, long dataSize) {
    if (f == nullptr) return;
    fseek(f, 4, SEEK_SET);
    uint32_t fileSize = 36 + dataSize;
    fwrite(&fileSize, 4, 1, f);
    fseek(f, 40, SEEK_SET);
    uint32_t dataChunkSize = dataSize;
    fwrite(&dataChunkSize, 4, 1, f);
}

// ─── 回调 ───────────────────────────────────────────────
class SynthCallbacks : public TTSCallbacks {
    void onResult(TTSResult * result, void * usrTag) override {
        const char * data = result->data();
        int len = result->len();
        int status = result->status();

        if (file == nullptr) {
            file = fopen(g_audioPath.c_str(), "wb");
            if (file == nullptr) {
                cerr << "ERROR: 无法创建音频文件: " << g_audioPath << endl;
                finish = true;
                return;
            }
            pcmDataSize = 0;
            writeWavHeader(file, 0);
        }

        fwrite(data, 1, len, file);
        pcmDataSize += len;

        if (status == 2) {
            updateWavHeader(file, pcmDataSize);
            fclose(file);
            file = nullptr;
            pcmDataSize = 0;
            cerr << "合成完成: " << g_audioPath << endl;
            finish = true;
        }
    }

    void onError(TTSError * error, void * usrTag) override {
        cerr << "ERROR: 错误码=" << error->code()
             << " 信息=" << error->errMsg()
             << " sid=" << error->sid() << endl;
        if (file != nullptr) {
            fclose(file);
            file = nullptr;
            pcmDataSize = 0;
        }
        finish = true;
    }
};

// ─── 命令行参数解析 ─────────────────────────────────────
struct Args {
    string text;
    string voice = "x4_yezi";
    int speed = 50;
    int volume = 50;
    string output;
    string appid;
    string apikey;
    string apisecret;
};

bool parseArgs(int argc, char const *argv[], Args &args) {
    for (int i = 1; i < argc; i++) {
        string key = argv[i];
        if (i + 1 >= argc) {
            cerr << "ERROR: 缺少参数值: " << key << endl;
            return false;
        }
        string val = argv[++i];
        if (key == "--text") args.text = val;
        else if (key == "--voice") args.voice = val;
        else if (key == "--speed") args.speed = stoi(val);
        else if (key == "--volume") args.volume = stoi(val);
        else if (key == "--output") args.output = val;
        else if (key == "--appid") args.appid = val;
        else if (key == "--apikey") args.apikey = val;
        else if (key == "--apisecret") args.apisecret = val;
        else {
            cerr << "ERROR: 未知参数: " << key << endl;
            return false;
        }
    }
    if (args.text.empty()) { cerr << "ERROR: --text 不能为空" << endl; return false; }
    if (args.output.empty()) { cerr << "ERROR: --output 不能为空" << endl; return false; }
    if (args.appid.empty()) { cerr << "ERROR: --appid 不能为空" << endl; return false; }
    if (args.apikey.empty()) { cerr << "ERROR: --apikey 不能为空" << endl; return false; }
    if (args.apisecret.empty()) { cerr << "ERROR: --apisecret 不能为空" << endl; return false; }
    return true;
}

// ─── main ───────────────────────────────────────────────
int main(int argc, char const *argv[]) {
    Args args;
    if (!parseArgs(argc, argv, args)) {
        cerr << "用法: " << argv[0]
             << " --text <文本> --voice <发音人> --speed <0-100> --volume <0-100>"
             << " --output <wav路径> --appid <APPID> --apikey <APIKEY> --apisecret <APISECRET>"
             << endl;
        return 1;
    }

    g_audioPath = args.output;

    // 初始化 SDK
    SparkChainConfig *config = SparkChainConfig::builder();
    config->appID(args.appid.c_str())
        ->apiKey(args.apikey.c_str())
        ->apiSecret(args.apisecret.c_str())
        ->workDir("./")
        ->logPath("online_tts_cli.log")
        ->logLevel(4); // WARN level — less verbose for CLI
    int ret = SparkChain::init(config);
    if (ret != 0) {
        cerr << "ERROR: SDK初始化失败, 错误码=" << ret << endl;
        return 2;
    }

    // 合成
    OnlineTTS tts(args.voice.c_str());
    SynthCallbacks cbs;
    tts.registerCallbacks(&cbs);
    tts.setParams("rdn", "1");
    tts.setParams("speed", args.speed);
    tts.setParams("volume", args.volume);

    cerr << "正在合成: voice=" << args.voice
         << " speed=" << args.speed << " volume=" << args.volume << endl;

    finish = false;
    ret = tts.arun(args.text);
    if (ret != 0) {
        cerr << "ERROR: 合成请求失败, 错误码=" << ret << endl;
        SparkChain::unInit();
        return 3;
    }

    int times = 0;
    while (!finish) {
        sleep(1);
        if (times++ > 60) {
            cerr << "ERROR: 合成超时 (60s)" << endl;
            if (file != nullptr) {
                fclose(file);
                file = nullptr;
            }
            SparkChain::unInit();
            return 4;
        }
    }

    SparkChain::unInit();

    // 检查文件是否生成成功
    if (FILE *f = fopen(args.output.c_str(), "rb")) {
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fclose(f);
        if (sz > 44) { // 大于 WAV 头
            return 0;
        }
    }
    cerr << "ERROR: 输出文件无效" << endl;
    return 5;
}
