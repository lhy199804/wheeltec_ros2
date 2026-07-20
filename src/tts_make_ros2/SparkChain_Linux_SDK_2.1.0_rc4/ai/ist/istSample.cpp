/*************************
 * IST（转写）Demo：上传 -> 建任务 -> 查询（不主动轮询，由用户每次点查询）
 *************************/
#include <cstdio>
#include <string>
#include <ctime>
#include <unistd.h>

#include "sparkchain.h"
#include "sc_ist.h"

using namespace std;
using namespace SparkChain;

#define GREEN "\033[32m"
#define YELLOW "\033[33m"
#define RED "\033[31m"
#define RESET "\033[0m"

/************************************* SDK 初始化参数 *************************************/
static char* APPID = "appid";
static char* APIKEY = "apikey";
static char* APISECRET = "apisecret";
static char* WORKDIR = "./";
static char* LOGPATH = "ist.log";
static int logLevel = 0;
/************************************* SDK 初始化参数 *************************************/

static string g_audioPath = "../../test_file/ist_test.pcm";
static string g_url;
static string g_taskId;
static string g_requestId;

static int initSDK()
{
    SparkChainConfig* config = SparkChainConfig::builder();
    config->appID(APPID)
        ->apiKey(APIKEY)
        ->apiSecret(APISECRET)
        ->workDir(WORKDIR)
        ->logPath(LOGPATH)
        ->logLevel(logLevel);
    return SparkChain::init(config);
}

static void uninitSDK()
{
    SparkChain::unInit();
}

class ISTCallbacksImpl : public ISTCallbacks {
public:
    void onResult(ISTResult* result, void* usrTag) override
    {
        (void)usrTag;
        const string& key = result->key();
        if (key == "uploadChunk") {
            printf(YELLOW "uploadChunk sid=%s\n" RESET, result->sid().c_str());
        } else if (key == "initUpload") {
            printf(YELLOW "initUpload sid=%s\n" RESET, result->sid().c_str());
        } else if (key == "completeUpload") {
            printf(GREEN "completeUpload sid=%s\n" RESET, result->sid().c_str());
            g_url = result->url();
            printf(GREEN "url: %s\n" RESET, g_url.c_str());
        } else if (key == "createTask") {
            printf(GREEN "createTask sid=%s\n" RESET, result->sid().c_str());
            g_taskId = result->taskId();
            printf(GREEN "taskId: %s\n" RESET, g_taskId.c_str());
        } else if (key == "queryTask") {
            printf(YELLOW "queryTask sid=%s status=%s\n" RESET, result->sid().c_str(), result->taskStatus().c_str());
            if (result->taskStatus() == "1" || result->taskStatus() == "2") {
                printf(YELLOW "当前暂未查询到最终结果，请待会儿再通过菜单选择 4 再次查询。\n" RESET);
            } else {
                printf(GREEN "转写结果: %s\n" RESET, result->result().c_str());
            }
        }
    }

    void onProcess(string process, void* usrTag) override
    {
        (void)usrTag;
        printf(YELLOW "process: %s\n" RESET, process.c_str());
    }

    void onError(ISTError* error, void* usrTag) override
    {
        (void)usrTag;
        printf(RED "onError code=%d key=%s msg=%s sid=%s\n" RESET,
            error->code(),
            error->key().c_str(),
            error->errMsg().c_str(),
            error->sid().c_str());
    }
};

static void printMenu()
{
    printf(GREEN "\n#################################\n" RESET);
    printf(GREEN "## IST 转写 Demo##\n" RESET);
    printf(GREEN "#################################\n" RESET);
    printf(YELLOW "默认音频: %s\n" RESET, g_audioPath.c_str());
    printf(GREEN "请选择:\n"
           "0:退出\n"
           "1:upload 整文件上传\n"
           "2:mpUpload 分片上传\n"
           "3:createTask(需先有 url，请等回调后再选)\n"
           "4:queryTask 查询一次\n"
           "5:stop 停止当前操作\n" RESET);
}

int main()
{
    int ret = initSDK();
    if (ret != 0) {
        printf(RED "SDK 初始化失败, 错误码:%d\n" RESET, ret);
        return ret;
    }

    IST ist;
    ISTCallbacksImpl cb;
    ist.registerCallbacks(&cb);

    ist.language("zh_cn");
    ist.domain("pro_ost_ed");
    ist.accent("mandarin");

    printMenu();

    int choice = 0;
    while (1) {
        printf(GREEN "\n请输入选择 (0-5): " RESET);
        if (scanf("%d", &choice) != 1) {
            int c;
            while ((c = getchar()) != '\n' && c != EOF) {
            }
            printf(RED "输入无效\n" RESET);
            continue;
        }
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }

        if (choice == 0) {
            break;
        }

        if (choice == 1) {
            printf(GREEN "upload ...\n" RESET);
            g_url.clear();
            g_requestId = string("upload_") + to_string((long long)time(nullptr));
            ret = ist.upload(g_audioPath, g_requestId, nullptr);
            if (ret != 0) {
                printf(RED "upload 失败 ret=%d\n" RESET, ret);
            } else {
                printf(YELLOW "请求已提交，请留意回调中的 url；未收到前请等待，勿选 3。\n" RESET);
            }
        } else if (choice == 2) {
            printf(GREEN "mpUpload ...\n" RESET);
            g_url.clear();
            g_requestId = string("mpupload_") + to_string((long long)time(nullptr));
            ret = ist.mpUpload(g_audioPath, g_requestId, 5 * 1024 * 1024, nullptr);
            if (ret != 0) {
                printf(RED "mpUpload 失败 ret=%d\n" RESET, ret);
            } else {
                printf(YELLOW "请求已提交，请留意回调中的 url；未收到前请等待，勿选 3。\n" RESET);
            }
        } else if (choice == 3) {
            if (g_url.empty()) {
                printf(RED "当前还没有 url，请先 1/2 上传并在回调中看到 url 后再试。\n" RESET);
                continue;
            }
            printf(GREEN "createTask ...\n" RESET);
            g_taskId.clear();
            g_requestId = string("create_") + to_string((long long)time(nullptr));
            ret = ist.createTask(g_requestId, g_url, "audio/L16;rate=16000", "raw", nullptr);
            if (ret != 0) {
                printf(RED "createTask 失败 ret=%d\n" RESET, ret);
            } else {
                printf(YELLOW "请求已提交，请留意回调中的 taskId；未收到前请勿选 4。\n" RESET);
            }
        } else if (choice == 4) {
            if (g_taskId.empty()) {
                printf(RED "当前还没有 taskId，请先 3 建任务并在回调中看到 taskId 后再试。\n" RESET);
                continue;
            }
            printf(GREEN "queryTask 一次 ...\n" RESET);
            ret = ist.queryTask(g_taskId, nullptr);
            if (ret != 0) {
                printf(RED "queryTask 失败 ret=%d\n" RESET, ret);
            }
        } else if (choice == 5) {
            printf(YELLOW "stop ...\n" RESET);
            ret = ist.stop();
            if (ret == 0) {
                printf(GREEN "stop 请求已发送\n" RESET);
            } else {
                printf(RED "stop 失败 ret=%d\n" RESET, ret);
            }
        } else {
            printf(RED "无效选择\n" RESET);
        }
    }

    printf(RED "已退出 ...\n" RESET);
    uninitSDK();
    return 0;
}
