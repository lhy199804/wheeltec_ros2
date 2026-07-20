/*************************
 * 超拟人合成Demo
 * create by wxw
 * 2024-12-17
 * ***********************/
#include "../../../include/sparkchain.h"
#include <iostream>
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
#include "../../../include/sc_tts.h" //超拟人需要用的头文件

#define GREEN "\033[32m"
#define YELLOW "\033[33m"
#define RED "\033[31m"
#define RESET "\033[0m"

using namespace SparkChain;
using namespace std;

// async status tag
static atomic_bool finish(false);
// result cache
string final_result = "";
static FILE * file = nullptr;
static long pcmDataSize = 0; // PCM数据总大小
char* audioPath = "./audio.wav";

// WAV文件参数（默认值）
const int SAMPLE_RATE = 16000;  // 采样率 16kHz
const int CHANNELS = 1;         // 声道数 1（单声道）
const int BITS_PER_SAMPLE = 16; // 位深度 16bit

/*************************************SDK初始化参数**********************************************************/
char * APPID     = "appid";                        //用户的APPID
char * APIKEY    = "apikey";                       //用户的APIKey
char * APISECRET = "apisecret";                    //用户的APISecret
char * WORKDIR   = "./";                                    //SDK工作目录，要求有读写权限
char * LOGPATH   = "personateTTS.log";                                //日志路径
int logLevel     = 0;                                     //日志等级。0：VERBOSE(日志最全)，1：DEBUG，2：INFO，3：WARN，4：ERROR，5：FATAL，100：OFF(关闭日志)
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

//超拟人合成监听回调
class PersonateCallbacks : public TTSCallbacks
{
    void onResult(TTSResult * result,void * usrTag) {

        const char * data = result->data();//音频数据
        int len           = result->len();//音频数据长度
        int status        = result->status();//数据状态
        string ced        = result->ced();//进度
        int seq           = result->seq();//数据序号
        string pybuf      = result->pybuf();//拼音结果
        string version    = result->version();//引擎版本号  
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

    void onError(TTSError * error, void * usrTag) {
        finish = true;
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
    }    
};

void deleteCacheAudioFile(){
    // 检查文件是否存在
    if (access(audioPath, F_OK) != -1) {
        // 删除文件
        remove(audioPath);
        file = nullptr;
    } 
}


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




void run_personateTTS_flow(){
    deleteCacheAudioFile();
    // 清理之前的状态
    if (file != nullptr) {
        fclose(file);
        file = nullptr;
    }
    pcmDataSize = 0;
    char *input[] = {"技术支持跑的快，全靠大佬们带。","2024年9月26日，星期四，小明在这一天开启了一段充满惊喜的冒险之旅。","床前明月光，疑似地上霜。"};
    finish = false;
    /***********
     * 设置发音人：
     * x4_lingxiaoxuan_oral，聆⼩璇，⼥：中⽂
     * x4_lingfeiyi_oral，聆飞逸，男：中⽂
     * ************/
    PersonateTTS tts("x5_lingxiaoxuan_flow");
    tts.sampleRate(16000);//输出音频的采样率。16K:16000, 8K:8000, 24K:24000
    tts.setParams("rdn", 0);

    // tts.url("");//支持动态设置url
    PersonateCallbacks *cbs = new PersonateCallbacks();
    tts.registerCallbacks(cbs);//注册监听回调
    int length = sizeof(input) / sizeof(input[0]);
    for(int i = 0; i < length; i++){

        int status = 0;//输入文本状态，0:开始,1:中间,2:结束
        if(i == 0){
            status = 0;
        }else if(i == length-1){
            status = 2;
        }else{
            status = 1;
        }

        printf(GREEN "用户输入:%s \n" RESET,input[i]);
        printf(YELLOW "音频合成中,请稍后...\n" RESET);
        tts.arun(input[i],status);
    }
    while (!finish)
    { // 等待结果返回退出
        sleep(1);
    }
    printf(GREEN "流式合成演示完成,请继续输入指令:\n0:一次性合成:用户一次性输入所有文本进行合成\n1:流式合成:用户多次输入文本进行合成\n2:退出\n" RESET);
}

void run_personateTTS_once(){
    /***********
     * 设置发音人：
     * x4_lingxiaoxuan_oral，聆⼩璇，⼥：中⽂
     * x4_lingfeiyi_oral，聆飞逸，男：中⽂
     * ************/
    PersonateTTS tts("x5_lingxiaoxuan_flow");
    // PersonateTTS tts("x4_lingfeizhe_oral");

    tts.sampleRate(16000);//输出音频的采样率。16K:16000, 8K:8000, 24K:24000

    // tts.url("");//支持动态设置url
    PersonateCallbacks *cbs = new PersonateCallbacks();
    tts.registerCallbacks(cbs);//注册监听回调
    const char* input = "燕子去了，有再来的时候；杨柳枯了，有再青的时候；桃花谢了，有再开的时候。但是，聪明的，你告诉我，我们的日子为什么一去不复返呢？";
    printf("输入：%s\n", input);
    int ret = tts.arun(input);
    if (ret != 0)
    {
        printf(RED "音频合成失败,错误码: %d\n" RESET, ret);
        finish = true;
    }
    int times = 0;
    while (!finish)
    { // 等待结果返回退出
        sleep(1);
        if (times++ > 20)
            break; // 等待十秒如果没有最终结果返回退出
    }

    printf(GREEN "一次性合成演示完成,请继续输入指令:\n0:一次性合成:用户一次性输入所有文本进行合成\n1:流式合成:用户多次输入文本进行合成\n2:退出\n" RESET);
}


void uninitSDK()
{
    // 全局逆初始化
    SparkChain::unInit();
}

int main(int argc, char const *argv[])
{
    int choice = 1; //演示模式选择，0：同步，1：异步。

    /* SDK初始化,初始化仅需全局初始化一次。*/
    int ret = initSDK();

    if (ret != 0)
    {
        printf(RED "\nSDK初始化失败!错误码:%d" RESET,ret);
        goto exit; //SDK初始化失败，退出
    }

    printf(GREEN "\n###############################################\n" RESET);
    printf(GREEN "##超拟人合成:用户输入文本,大模型合成音频##\n" RESET);
    printf(GREEN "#################################################\n" RESET);
    printf(GREEN "演示示例选择:\n0:一次性合成:用户一次性输入所有文本进行合成\n1:流式合成:用户多次输入文本进行合成\n2:退出\n" RESET);

    while(1)
    {
        scanf("%d", &choice);
        if(choice == 1){
            printf(GREEN "流式合成演示\n" RESET);
            run_personateTTS_flow();
        }else if(choice == 0){
            printf(GREEN "一次性合成演示\n" RESET);
            run_personateTTS_once(); 
        }else{
            break;
        }
    }

exit:
	printf(RED "已退出演示 ...\n" RESET);
	uninitSDK(); //退出    
}
