#include <iostream>
#include <string>
#include <fstream>
#include <unistd.h>
#include "sc_imageTrans.h"
#include "sparkchain.h"
// #include "vld.h"

using namespace std;
using namespace SparkChain;

/*************************************SDK初始化参数**********************************************************/
char * APPID     = "appid";                        //用户的APPID
char * APIKEY    = "apikey";                       //用户的APIKey
char * APISECRET = "apisecret";                    //用户的APISecret
char * WORKDIR   = "./";                                    //SDK工作目录，要求有读写权限
char* LOGPATH   = "imageTrans.log";                          //日志路径
int logLevel     = 0;                                     //日志等级。0：VERBOSE(日志最全)，1：DEBUG，2：INFO，3：WARN，4：ERROR，5：FATAL，100：OFF(关闭日志)
/*************************************SDK初始化参数**********************************************************/


bool isFinish = false;
class TestCallbacks :public ImageTransCallbacks
{
	void onResult(ImageTransResult* result, void* usrTag)
	{
		string itsImage = result->itsImage();
		if (!itsImage.empty())
		{
			FILE* fin = fopen("its_image_OutPut.jpg", "wb");
			cout << "save itsImage into its_image_OutPut.jpg" << endl;
			fwrite(itsImage.c_str(), sizeof(char), itsImage.size(), fin);
			fclose(fin);
		}

		string itsOutput = result->itsOutput();
		if (!itsOutput.empty())
		{
			FILE* fin = fopen("itsOutput.json", "wb");
			cout << "itsOutput: " << itsOutput << endl;
			cout << "save itsOutput into itsOutput.json" << endl;
			fwrite(itsOutput.c_str(), sizeof(char), itsOutput.size(), fin);
			fclose(fin);
		}

		int blockSize = result->blockText().size();
		cout <<"blockSize: " << blockSize << endl;
		for (int i = 0; i < blockSize; ++i)
		{
			cout << "src: " << result->blockText()[i]->src() << endl;
			cout << "dst: " << result->blockText()[i]->dst() << endl;
		}

		if (result->status() == 3)
		{
			isFinish = true;
		}
	}
	void onError(ImageTransError* error, void* usrTag)
	{
		cout << error->code() << ": " << error->errMsg() << endl;
        isFinish = true;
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

void uninitSDK()
{
    // SDK逆初始化
    SparkChain::unInit();
}

int run_imageTrans()
{
	
	int ret = 0;
	ImageTrans imts;
	imts.ocrLanguage("ch_en");
	imts.fromLanguage("cn");
	imts.toLanguage("en");
	TestCallbacks iCallback;
	imts.registerCallbacks(&iCallback);


	string image = "../../test_file/test.jpg";
	fstream fin(image, ios::in | ios::binary);
	if(!fin.is_open())
		cout << "open image failed" << endl;
	fin.seekg(0, ios::end);
	size_t fileSize = fin.tellg();
	fin.seekg(0, ios::beg);

	char* imagaData = new char[fileSize];
	fin.read(imagaData, fileSize);
	fin.close();

	imts.returnType(3);
	ret = imts.arun(imagaData, fileSize, "jpg");
	if (ret != 0)
    {
		cout << "error: " << ret << endl;
        return -1;
    }

    while (!isFinish)
	{
		usleep(500);
	}

    cout << "imageTrans finished" << endl;

	return 0;
}

int main()
{
	int ret = initSDK();
	if (ret != 0)
	{
		cout << "initSDK failed" << endl;
		return -1;
	}
	run_imageTrans();
	uninitSDK();

	return 0;
}
