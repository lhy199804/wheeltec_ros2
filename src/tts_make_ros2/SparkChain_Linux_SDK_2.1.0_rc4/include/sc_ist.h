#ifndef __SC_IST_API_H__
#define __SC_IST_API_H__

#include <string>
#include <vector>
#include "sc_type.h"

using namespace std;

namespace SparkChain {

class SPARKCHAIN_API ISTResult {
public:
    virtual ~ISTResult(){}
    virtual int code() = 0;
    virtual string key() = 0;
    virtual string sid() = 0;
    virtual string url() = 0;
    virtual string taskId() = 0;
    virtual string taskStatus() = 0;
    virtual string taskType() = 0;
    virtual string result() = 0;
    virtual string rawResult() = 0;
    
};

class SPARKCHAIN_API ISTError {
public: 
    virtual int code() = 0;
    virtual string key() = 0;
    virtual string errMsg() = 0;
    virtual string sid() = 0;
};

class SPARKCHAIN_API ISTCallbacks {
public:
    virtual void onResult(ISTResult* result, void* usrTag) = 0;
    virtual void onProcess(string process, void* usrTag) = 0;
    virtual void onError(ISTError * error, void* usrTag) = 0;
};

class SPARKCHAIN_API IST
{
public:
    IST();
    ~IST();

    //business params
    void requestId(string requestId);
    void language(string language);
    void domain(string domain);
    void accent(string accent);
    void callbackUrl(string callbackUrl);
    void vsppOn(int vsppOn);
    void speakerNum(int speakerNum);
    void outputType(int outputType);
    void postprocON(int postprocON);
    void pd(string pd);
    void duration(int duration);
    void enableSubtitle(int enableSubtitle);
    void smoothproc(bool smoothproc);
    void colloqproc(bool colloqproc);
    void languageType(int languageType);
    void vto(int vto);
    void dhw(string dhw);

    void setParams(string key, const char* value);
    void setParams(string key, int value);
    void setParams(string key, bool value);

    void registerCallbacks(ISTCallbacks* cbs);

    //API
    /***
     * 上传音频文件
     * @param audioPath 音频文件路径
     * @param requestId 请求ID
     * @param usrTag 用户自定义数据
     * @return 0表示成功，其他表示失败
     */
    int upload(string audioPath,string requestId,void *usrTag = nullptr);
    /***
     * 分片上传音频文件
     * @param audioPath 音频文件路径
     * @param requestId 请求ID
     * @param partSize 分片大小
     * @param usrTag 用户自定义数据
     * @return 0表示成功，其他表示失败
     */
    int mpUpload(string audioPath,string requestId,int partSize,void *usrTag = nullptr);
    /***
     * 创建任务
     * @param requestId 请求ID
     * @param audioUrl 音频文件URL
     * @param format 音频的采样率支持16k,audio/L16;rate=16000
     * @param encoding 音频数据格式：wav、pcm（传参raw），mp3（传参lame）
     * @param usrTag 用户自定义数据
     * @return 0表示成功，其他表示失败
     */
    int createTask(string requestId, string audioUrl, string format, string encoding, void *usrTag = nullptr);
    /***
     * 查询任务
     * @param taskId 任务ID
     * @param usrTag 用户自定义数据
     * @return 0表示成功，其他表示失败
     */
    int queryTask(string taskId, void *usrTag = nullptr);

    int stop();

private:
    class Impl;
    Impl *mImpl;
};
}

#endif