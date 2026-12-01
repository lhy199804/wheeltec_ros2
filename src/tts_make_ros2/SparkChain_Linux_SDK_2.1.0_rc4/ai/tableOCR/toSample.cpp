/*************************
 * 表格识别Demo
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
#include "sparkchain.h"
#include "sc_tableOCR.h"//识别需要的头文件

#define GREEN "\033[32m"
#define YELLOW "\033[33m"
#define RED "\033[31m"
#define RESET "\033[0m"

using namespace SparkChain;
using namespace std;

/*************************************SDK初始化参数**********************************************************/
char * APPID     = "appid";                        //用户的APPID
char * APIKEY    = "apikey";                       //用户的APIKey
char * APISECRET = "apisecret";                    //用户的APISecret
char * WORKDIR   = "./";                                    //SDK工作目录，要求有读写权限
char* LOGPATH   = "tableOCR.log";                          //日志路径
int logLevel     = 0;                                     //日志等级。0：VERBOSE(日志最全)，1：DEBUG，2：INFO，3：WARN，4：ERROR，5：FATAL，100：OFF(关闭日志)
string RTASRAPIKEY = "a9e910c837d98e603ac056bc23bc0bd9";//您的RTASRAPIKEY，请从控制台 https://console.xfyun.cn/services/rta 中查看APIKey的值填入此处。
/*************************************SDK初始化参数**********************************************************/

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

void uninitSDK()
{
    // SDK逆初始化
    SparkChain::unInit();
}


class TableOCRCallbacksImpl :public TableOCRCallbacks
{
public:
	void onResult(TableOCRResult* result, void* usrTag) override
	{
		cout << "sid: " << result->sid() << endl;
		//cout << "result: " << result->resultAll() << endl;
		for (auto table : result->tables())
			cout << table << endl;
	}

	void onError(TableOCRError* error, void* usrTag)
	{
		cout << "err: " << error->code() << endl;
	}
};

void testTableOCR()
{
	int ret = 0;
	TableOCR tocr;
	TableOCRCallbacksImpl t_callback;
	tocr.registerCallbacks(&t_callback);

	tocr.resultFormat("json");

	string image = "../../test_file/testTableOCR.jpg";
	fstream fin(image, ios::in | ios::binary);
	if (!fin.is_open())
	{
		cout << "open image failed!" << endl;
		return;
	}
	fin.seekg(0, ios::end);
	size_t fileSize = fin.tellg();
	fin.seekg(0, ios::beg);


	char* imagaData = new char[fileSize];
	fin.read(imagaData, fileSize);
	fin.close();

	ret = tocr.arun(imagaData, fileSize, "jpg");
	if (ret != 0)
		cout << "error: " << ret << endl;

	usleep(3*1000*1000);

	return;
}

int main()
{
    int ret = initSDK();
    if (ret != 0)
    {
        cout << "initSDK failed" << endl;
        return -1;
    }
    testTableOCR();
    uninitSDK();
    return 0;
}