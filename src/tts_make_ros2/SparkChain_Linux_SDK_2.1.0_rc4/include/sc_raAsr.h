#ifndef __SC_RAASR_API_H
#define __SC_RAASR_API_H


#include <string>
#include <vector>
#include "sc_type.h"

using namespace std;

namespace SparkChain {

    class SPARKCHAIN_API RaAsrTransResult
    {
    public:
        virtual ~RaAsrTransResult() {}
        virtual string segId() = 0;
        virtual string dst() = 0;
        virtual int bg() = 0;
        virtual int ed() = 0;
        virtual vector<string> tags() = 0;
        virtual vector<string> roles() = 0;
};

class SPARKCHAIN_API RaAsrResult {
public:
    virtual ~RaAsrResult(){}

    //common
    virtual int code() = 0;
    virtual string orderResult() = 0;

    //国内
    virtual int status() = 0;
    virtual string orderId() = 0;
    virtual long originalDuration() = 0;
    virtual long realDuration() = 0;
    virtual long expireTime() = 0;
    virtual int taskEstimateTime() = 0;
    virtual vector<RaAsrTransResult*> transResult() = 0;

    //海外
    virtual string OstTaskStatus() = 0;
    virtual string OstSid() = 0;
    virtual string OstTaskId() = 0;
    virtual string OstTaskType() = 0;
};

class SPARKCHAIN_API RaAsrError {
public: 
    //common
    virtual int code() = 0;
    virtual string errMsg() = 0;

    //国内
    virtual string orderId() = 0;
    virtual int failType() = 0;
    
    //海外
    virtual string OstTaskId() = 0;
    virtual string OstTaskStatus() = 0;
    virtual string OstTaskType() = 0;
    virtual string OstSid() = 0;
    
};

class SPARKCHAIN_API RaAsrCallbacks {
public:
    virtual void onResult(RaAsrResult* result, void* usrTag) = 0;
    virtual void onError(RaAsrError * error, void* usrTag) = 0;
    virtual void onProcess(double dltotal, double dlnow, double ultotal, double ulnow, void* usrTag) = 0;
};


class SPARKCHAIN_API RAASR
{
public:
    RAASR(const string apiKey);
    RAASR(const string apiKey, REGION_TYPE regionType);
    ~RAASR();

    //common
    void pd(string pd);
    void callbackUrl(string callbackUrl);
    void languageType(int languageType);
    void engSegMax(int engSegMax);
    void engSegMin(int engSegMin);
    void engSegWeight(float engSegWeight);
    void engSmoothproc(bool engSmoothproc);
    void engColloqproc(bool engColloqproc);
    void engVadMdn(int engVadMdn);
    void engVadMargin(int engVadMargin);
    void engRlang(int engRlang);

    void setParams(string key, const char* value);
    void setParams(string key, int value);
    void setParams(string key, bool value);

    //国内
    void language(string language);
    void resultType(string resultType);
    void hotWord(string hotWord);
    void candidate(int candidate);
    void roleType(int roleType);
    void roleNum(int roleNum);
    void audioMode(string audioMode);
    void audioUrl(string audioUrl);
    void standardWav(int standardWav);
    void trackMode(int trackMode);
    void transLanguage(string transLanguage);
    void transMode(int transMode);

    //海外
    // common params
    void OstUid(string uid);
    void OstDeviceId(string deviceId);
    //void OstRequestId(string requestId);
    void OstDeviceImei (string deviceImei);
    void OstDeviceImsi (string deviceImsi);
    void OstDeviceMac(string deviceMac);
    void OstDeviceOther(string deviceOther);
    void OstNetType (string netType);
    void OstNetIsp(string netIsp);
    void OstAppVer(string appVer);

    //business params
    void OstTaskType(string taskType);
    void OstFormat(string format);
    void OstEncoding(string encoding);
    void OstAudioSize(int audioSize);
    void OstAudioSrc(string audioSrc);
    void OstCallbackKey(string callbackKey);
    void OstCallbackSecret(string callbackSecret);
    void OstFeatureList(vector<string>& featureList);
    void OstProcinfoOn(int procinfoOn);
    void OstVsppOn(int vsppOn);
    void OstSpeakerNum(int speakerNum);
    void OstOutputType(int outputType);
    void OstPostprocOn(int procinfoOn);
    void OstResegment(int resegment);
    void OstResId(string resId);
    void OstDuration(int duration);
    void OstResUrl(string resUrl);
    void OstPersonalization(string key, string value);
    void OstEnableSubtitle(int enableSubtitle);
    void OstVto(int vto);
    void OstDhw(string dhw);
    void OstNbest(int nbest);
    void OstCombineMax(int combineMax);
    void OstNunum(int nunum);

    void registerCallbacks(RaAsrCallbacks* cbs);

    /// @brief 上传音频
    /// @param audio 音频文件路径(仅国内支持)，或者音频链接，国内需设置audioMode为urlLink
    /// @param requestId 仅海外支持，表示请求id，必传；国内可传空值
    /// @param usrTag 
    /// @return 
    int uploadAsync(string audio, string requestId, void *usrTag = nullptr);

    /// @brief 查询订单状态
    /// @param orderId 订单id
    /// @param usrTag 
    /// @return 
    int getResultOnceAsync(string orderId, void* usrTag = nullptr);

    /// @brief 仅支持国内，停止上传音频
    /// @return 
    int stop();

    /// @brief 重试任务，仅海外支持
    /// @param orderId 订单id
    /// @param usrTag 
    /// @return 
    int OstRetryTask(string orderId, void *usrTag = nullptr);

    /// @brief 取消任务，仅海外支持
    /// @param orderId 订单id
    /// @param requestId 客户端用于标记任务的唯一id，最大长度64字符，由客户端保证唯一性，服务回调结果时会会包含此参数
    /// @param usrTag 
    /// @return 
    int OstCancelTask(string orderId, string requestId, void *usrTag = nullptr);

    /// @brief 删除任务，仅海外支持
    /// @param orderId 订单id
    /// @param requestId 客户端用于标记任务的唯一id，最大长度64字符，由客户端保证唯一性，服务回调结果时会会包含此参数
    /// @param usrTag 
    /// @return 
    int OstDeleteTask(string orderId, string requestId, void *usrTag = nullptr);

private:
    class Impl;
    Impl* mImpl;
};
}

#endif  // __SC_RAASR_API_H