#include <iostream>
/*************************
 * 在线合成Demo
 * create by wxw
 * 2024-12-17
 * ***********************/
#include <string>
#include <atomic>
#include <fstream>
#include <vector>
#include <unistd.h>
#include <regex>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../../include/sparkchain.h"
#include "../../include/sc_tts.h"


#define GREEN "\033[32m"
#define YELLOW "\033[33m"
#define RED "\033[31m"
#define RESET "\033[0m"

using namespace SparkChain;
using namespace std;

// async status tag
static atomic_bool finish(false);

static FILE * file = nullptr;
static long pcmDataSize = 0; // PCM数据总大小
int choice = 1; //演示模式选择。
char* audioPath = "./audio.wav";

// WAV文件参数（默认值）
const int SAMPLE_RATE = 16000;  // 采样率 16kHz
const int CHANNELS = 1;         // 声道数 1（单声道）
const int BITS_PER_SAMPLE = 16; // 位深度 16bit

/*************************************SDK初始化参数**********************************************************/
char * APPID     = "YOUR_APP_ID";                        //用户的APPID
char * APIKEY    = "YOUR_API_KEY";                       //用户的APIKey
char * APISECRET = "YOUR_API_SECRET";                    //用户的APISecret
char *WORKDIR   = "./";                                 // SDK工作目录，要求有读写权限
char* LOGPATH   = "onlineTTS.log";
int logLevel    = 1;                                   // 日志等级。0：VERBOSE(日志最全)，1：DEBUG，2：INFO，3：WARN，4：ERROR，5：FATAL，100：OFF(关闭日志)
/*************************************SDK初始化参数**********************************************************/

// 写入WAV文件头
void writeWavHeader(FILE* file, long dataSize) {
    if (file == nullptr) return;
    
    // RIFF chunk
    fwrite("RIFF", 1, 4, file);
    uint32_t fileSize = 36 + dataSize; // 文件总大小 - 8
    fwrite(&fileSize, 4, 1, file);
    fwrite("WAVE", 1, 4, file);
    
    // fmt chunk
    fwrite("fmt ", 1, 4, file);
    uint32_t fmtSize = 16; // PCM格式固定为16
    fwrite(&fmtSize, 4, 1, file);
    uint16_t audioFormat = 1; // PCM = 1
    fwrite(&audioFormat, 2, 1, file);
    uint16_t numChannels = CHANNELS;
    fwrite(&numChannels, 2, 1, file);
    uint32_t sampleRate = SAMPLE_RATE;
    fwrite(&sampleRate, 4, 1, file);
    uint32_t byteRate = SAMPLE_RATE * CHANNELS * BITS_PER_SAMPLE / 8;
    fwrite(&byteRate, 4, 1, file);
    uint16_t blockAlign = CHANNELS * BITS_PER_SAMPLE / 8;
    fwrite(&blockAlign, 2, 1, file);
    uint16_t bitsPerSample = BITS_PER_SAMPLE;
    fwrite(&bitsPerSample, 2, 1, file);
    
    // data chunk
    fwrite("data", 1, 4, file);
    uint32_t dataChunkSize = dataSize;
    fwrite(&dataChunkSize, 4, 1, file);
}

// 更新WAV文件头中的数据大小字段
void updateWavHeader(FILE* file, long dataSize) {
    if (file == nullptr) return;
    
    // 更新RIFF chunk size (位置4-7)
    fseek(file, 4, SEEK_SET);
    uint32_t fileSize = 36 + dataSize;
    fwrite(&fileSize, 4, 1, file);
    
    // 更新data chunk size (位置40-43)
    fseek(file, 40, SEEK_SET);
    uint32_t dataChunkSize = dataSize;
    fwrite(&dataChunkSize, 4, 1, file);
}

class onlineTTSCallbacks : public TTSCallbacks {
    void onResult(TTSResult * result,void * usrTag) override {
        const char * data = result->data();//音频数据
        int len           = result->len();//音频数据长度
        int status        = result->status();//数据状态
        string ced        = result->ced();//进度
        string sid        = result->sid();//sid  

        if (file == nullptr) {
            // 第一次打开文件，写入WAV头（数据大小先写0，最后再更新）
            file = fopen(audioPath, "wb");
            if (file == nullptr) {
                printf(RED "无法创建音频文件: %s\n" RESET, audioPath);
                finish = true;
                return;
            }
            pcmDataSize = 0;
            writeWavHeader(file, 0); // 先写入空的WAV头
        }
        
        // 写入PCM数据
        fwrite(data, 1, len, file);
        pcmDataSize += len;
        
        if (status == 2) {
            // 合成完成，更新WAV头中的数据大小字段
            updateWavHeader(file, pcmDataSize);
            fclose(file);
            file = nullptr;
            pcmDataSize = 0;
            printf(YELLOW "音频合成完成,音频保存路径: %s\n" RESET, audioPath);
            finish = true;
        }
    }

    void onError(TTSError * error, void * usrTag) override {        
        int errCode   = error->code();//错误码
        string errMsg = error->errMsg();//错误信息
        string sid    = error->sid();//sid
        printf(RED "请求出错,错误码: %d,错误信息:%s,交互sid:%s\n" RESET, errCode, errMsg.c_str(), sid.c_str());
        
        // 出错时也要关闭文件
        if (file != nullptr) {
            fclose(file);
            file = nullptr;
            pcmDataSize = 0;
        }
        finish = true;
    }    
};


/***
 * SDK初始化
 * ***/
int initSDK()
{
    SparkChainConfig *config = SparkChainConfig::builder();
    config->appID(APPID)        // 你的appid
        ->apiKey(APIKEY)        // 你的apikey
        ->apiSecret(APISECRET)   // 你的apisecret
        ->workDir(WORKDIR)
        ->logPath(LOGPATH)
        ->logLevel(logLevel); 
    int ret = SparkChain::init(config);
    return ret;
}

void run_TTS(){   
    /***********
     * 构造参数:
     * vcn:发音人
     * xiaoyan:讯飞小燕
     * aisjiuxu:讯飞许久
     * aisxping:讯飞小萍
     * aisjinger:讯飞小婧
     * aisbabyxu:讯飞许小宝
     
     * x4_yezi:讯飞小露 声音最拟人
     * x4_xiaoyan：讯飞小燕 比前面的讯飞小燕效果好，不会有奇怪的断句
     * ************/    
    OnlineTTS tts("x4_yezi");
    onlineTTSCallbacks cbs{};
    tts.registerCallbacks(&cbs);
    tts.setParams("rdn", "1"); 

    char input[] = "你好，我是星刃V2全尺寸多功能人形机器人，来自西安航天赛能自动化科技有限公司。";
    int loop = 1;
    while(loop--)
    {
        printf(GREEN "请输入要合成的文本，如要退出请输入q。\n" RESET);
        // if(fgets(input, sizeof(input), stdin) == NULL){
        //     printf(RED "读取输入时出错\n" RESET);
        //     break;
        // }
        // 去掉换行符
        size_t len = strlen(input);
        if (len > 0 && input[len - 1] == '\n') {
            input[len - 1] = '\0';
        }
        // 判断是否输入了'q'
        if (!strcmp(input, "q")) {
            break;
        }else if(!strcmp(input, "")){
            continue;
        }
        // 清理之前的状态
        if (file != nullptr) {
            fclose(file);
            file = nullptr;
        }
        pcmDataSize = 0;
        finish = false;
        printf(YELLOW "正在合成中,请稍后... \n" RESET);

        int ret = tts.arun(input);//arun方法设计存在一个问题，即自定义标识无法设置成int型
        if (ret != 0)
        {
            printf(RED "合成请求失败,错误码: %d\n" RESET, ret);
            finish = true;
            break;
        }
        int times = 0;
        while (!finish)
        { // 等待结果返回退出
            sleep(1);
            if (times++ > 20) // 等待十秒如果没有最终结果返回退出
                break;
        }
    }

}


void uninitSDK()
{
    // SDK逆初始化
    SparkChain::unInit();
}

int main(int argc, char const *argv[])
{
    /* SDK初始化,初始化仅需全局初始化一次。*/
    int ret = initSDK();

    if (ret != 0)
    {
        printf(RED "\nSDK初始化失败!错误码:%d\n" RESET,ret);
        goto exit; //SDK初始化失败，退出
    }

    printf(GREEN "\n####################################\n" RESET);
    printf(GREEN "##在线合成:用户输入文本，在线合成出音频##\n" RESET);
    printf(GREEN "######################################\n" RESET);
    printf(RED "当前为默认发音人xiaoyan。如需体验其他发音人，请先获得授权，然后在demo中修改发音人体验。\n" RESET);
    run_TTS();
exit:
	printf(RED "已退出演示 ...\n" RESET);
	uninitSDK(); //退出    
}
