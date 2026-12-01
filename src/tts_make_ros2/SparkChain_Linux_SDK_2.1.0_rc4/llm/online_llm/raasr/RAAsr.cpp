/*************************
 * 实时语音转写Demo
 * create by wxw
 * 2024-12-17
 * ***********************/
#include <iostream>
#include <string>
#include <atomic>
#include <fstream>
#include <vector>
#include <unistd.h>
#include <regex>
#include <thread>
#include <condition_variable>
#include <queue>
#include "../../../include/sparkchain.h"
#include "../../../include/sc_raAsr.h"//识别需要的头文件

#define GREEN "\033[32m"
#define YELLOW "\033[33m"
#define RED "\033[31m"
#define RESET "\033[0m"

using namespace SparkChain;
using namespace std;


mutex mtx;
condition_variable cv;
queue<int> message_queue;

#define START 1
#define STOP 2
#define EXIT 3

/*************************************SDK初始化参数**********************************************************/
char * APPID     = "appid";                        //用户的APPID
char * APIKEY    = "apikey";                       //用户的APIKey
char * APISECRET = "apisecret";                    //用户的APISecret
char * RAASRAPIKEY = "33a14c1345f7a7f810b251d9e2e82cf1";        //您的RAASRAPIKEY，请从控制台https://console.xfyun.cn/services/lfasr 中查看SecretKey的值，填入此处。
char * WORKDIR   = "./";                                    //SDK工作目录，要求有读写权限
int logLevel     = 0;                                      //日志等级。0：VERBOSE(日志最全)，1：DEBUG，2：INFO，3：WARN，4：ERROR，5：FATAL，100：OFF(关闭日志)
/*************************************SDK初始化参数**********************************************************/

int initSDK()
{
    // 全局初始化
    SparkChainConfig *config = SparkChainConfig::builder();
    config->appID(APPID)       // 你的appid
        ->apiKey(APIKEY)       // 你的apikey
        ->apiSecret(APISECRET) // 你的apisecret
        ->workDir("./")
        ->logPath("raasr.log")
        ->logLevel(666);
    int ret = SparkChain::init(config);
    printf(RED "\ninit SparkChain result:%d\n" RESET, ret);
    return ret;
}

void uinitSDK()
{
    // 全局逆初始化
    SparkChain::unInit();
}

char *audioPath = "../../test_file/cn_test.pcm";
string orderId = "";
bool isEnd = false;
class RaAsrCallbacksImpl : public RaAsrCallbacks
{
    void onResult(RaAsrResult *result, void *usrTag)
    {
        int status = result->status();                      // 订单流程状态
        string orderResult = result->orderResult();         // 转写结果(返回的是云端转写的原始结果，开发者自行解析)
        orderId = result->orderId();                        // 订单号
        long originalDuration = result->originalDuration(); // 原始音频时长
        long realDuration = result->realDuration();         // 真实音频时长
        int taskEstimateTime = result->taskEstimateTime();  // 订单预估耗时
        string ostTaskId = result->OstTaskId();
        if(!ostTaskId.empty())
        {
            orderId = ostTaskId;
        }
        string ostTaskStatus = result->OstTaskStatus();
        string ostTaskType = result->OstTaskType();
        string ostSid = result->OstSid();
        // 以下为翻译结果，开发者根据需求自行获取
        vector<RaAsrTransResult *> transResult = result->transResult(); // 获取翻译结果
        for (RaAsrTransResult *raAsrTransResult : transResult)
        {
            int bg = raAsrTransResult->bg();                  // 开始时间
            int ed = raAsrTransResult->ed();                  // 结束时间
            string dst = raAsrTransResult->dst();             // 翻译结果
            string segId = raAsrTransResult->segId();         // 段落序号
            vector<string> tags = raAsrTransResult->tags();   // 标签
            vector<string> roles = raAsrTransResult->roles(); // 角色
        }

        printf(YELLOW "status: %d" RESET "\n", status);
        printf(YELLOW "orderId: %s" RESET "\n", orderId.c_str());
        printf(YELLOW "taskEstimateTime: %d" RESET "\n", taskEstimateTime);
        printf(YELLOW "orderResult: %s" RESET "\n", orderResult.c_str());

        // printf(GREEN "taskStatus: %s\n" RESET, ostTaskStatus.c_str());
        // printf(GREEN "taskId: %s\n" RESET, ostTaskId.c_str());

        isEnd = true;
    }
    void onError(RaAsrError *error, void *usrTag)
    {
        string orderId = error->orderId(); // 订单号
        int errCode = error->code();       // 错误码
        string errMsg = error->errMsg();   // 错误信息
        cout << errCode << ": " << errMsg << endl;
        isEnd = true;
    }

    void onProcess(double dltotal, double dlnow, double ultotal, double ulnow, void *usrTag)
    {
        cout << "上传进度 - 总计: " << ultotal << " 字节, 已上传: " << ulnow << " 字节" << endl;
    }
};



void commandFunc(RAASR *raasr, const string &audioPath)
{
    thread tRun;
    bool oversea = false;
    string requestId = "123456";
    while (1)
    {
        unique_lock<mutex> lck(mtx);
        cv.wait(lck, []
                { return !message_queue.empty(); });
        int message = message_queue.front();
        message_queue.pop();
        if (message == START)
        {
            // tRun=thread(asrRun,raasr,audioPath);
            int ret = raasr->uploadAsync(audioPath, requestId);
            if (ret != 0)
            {
                cout << "aRun error!" << ret << endl;
                return;
            }
            cout << "strat ok" << endl;
        }
        else if (message == STOP)
        {
            raasr->stop();
            cout << "stop ok" << endl;
        }
        else if (message == EXIT)
            break;

        // if(tRun.joinable())
        //     tRun.join();
    }
}

void run_raAsr(int mode)
{
    isEnd = false;
    int ret = 0;
    string audioPath;
    string language;
    RAASR raAsr("", REGION_TYPE::REGION_CN_LLM); // RTASR 初始化
    RaAsrCallbacksImpl mRAASRCallbacks;
    raAsr.registerCallbacks(&mRAASRCallbacks);
    string resultOut;
    string requestId = "123456";

    raAsr.setParams("language", "autodialect");
    if(mode == 0){
        audioPath = "../../../test_file/test_1.pcm";
        raAsr.setParams("duration", "4812");
    }else if(mode == 1){
        raAsr.setParams("duration", "53414");
        raAsr.audioMode("urlLink");
        raAsr.audioUrl("https://openres.xfyun.cn/xfyundoc/2025-02-18/36999aa7-d68d-47ca-b254-8dcf68402eb5/1739867975848/hope.pcm");
        audioPath = "https://openres.xfyun.cn/xfyundoc/2025-02-18/36999aa7-d68d-47ca-b254-8dcf68402eb5/1739867975848/hope.pcm";
    }


    if(mode < 2)
    {
        printf(YELLOW "音频文件路径: %s\n" RESET, audioPath.c_str());
        raAsr.uploadAsync(audioPath, requestId);
        while (!isEnd)
        { // 等待结果返回退出
            usleep(10 * 1000);
        }
        isEnd = false;
    }
    else if(mode == 2)
    {
        printf(YELLOW "异步获取一次结果\n" RESET);
        raAsr.getResultOnceAsync(orderId);
        while (!isEnd)
        { // 等待结果返回退出
            usleep(10 * 1000);
        }
    }
    
    printf(GREEN "演示示例选择:\n0:异步上传音频文件\n1:异步上传音频url\n2:异步获取一次结果\n3:退出\n" RESET);
}

int main()
{
    int ret = 0;
    int choice = 1; // 演示模式选择。
    int regionChoice = 0; // 地区选择

    ret = initSDK();
    if (ret != 0)
    {
        cout << "init sdk failed" << endl;
        return ret;
    }

    printf(GREEN "\n###############################\n" RESET);
    printf(GREEN "##语音转写:用户输入音频,转写出文本##\n" RESET);
    printf(GREEN "#################################\n" RESET);

    
    printf(GREEN "演示示例选择:\n0:异步上传音频文件\n1:异步上传音频url\n2:异步获取一次结果\n3:退出\n" RESET);

    while (1)
    {
        scanf("%d", &choice);
        if (choice < 3)
        {
            printf(YELLOW "异步上传音频演示\n" RESET);
            run_raAsr(choice);
        }
        else
        {
            break;
        }
    }

    uinitSDK();

    return ret;
}