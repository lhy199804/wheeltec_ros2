#ifndef SC_RTASR_API_H
#define SC_RTASR_API_H

#include <string>
#include <vector>
#include "sc_type.h"
#include <memory>
using namespace std;

namespace SparkChain {



    class SPARKCHAIN_API RtTransResult {
    public:
        virtual ~RtTransResult() {}
        virtual int status() = 0;
        virtual string src() = 0;
        virtual string dst() = 0;
    };

    class SPARKCHAIN_API RtAsrResult {
    public:
        virtual ~RtAsrResult() {}
        //common
        virtual int status() = 0;
        virtual string sid() = 0;
        virtual string rawResult() = 0;
        virtual string data() = 0;
        //国内
        virtual RtTransResult* transResult() = 0;
        //海外
        virtual string OstContextId() = 0;
    };

    class SPARKCHAIN_API RtAsrError {
    public:
        //common
        virtual int code() = 0;
        virtual string errMsg() = 0;
        virtual string sid() = 0;
        //海外
        virtual string OstContextId() = 0;
    };

    class SPARKCHAIN_API RtAsrCallbacks {
    public:
        virtual void onResult(RtAsrResult* result, void* usrTag) = 0;
        virtual void onError(RtAsrError* error, void* usrTag) = 0;
    };

    class SPARKCHAIN_API RTASR {
    public:
        RTASR(const string apiKey);
        RTASR(const string apiKey,const REGION_TYPE regionType); //适配欧洲站点
        //RTASR(string fromlanguage, string tolanguage);
        ~RTASR();

        //common
        void lang(string lang);
        void punc(string punc);
        void pd(string pd);
        void vadMdn(int vadMdn);

        void setParams(string key, const char* value);
        void setParams(string key, int value);
        void setParams(string key, bool value);

        //国内
        void transType(string transType);
        void transStrategy(int transStrategy);
        void targetLang(string targetLang);
        void roleType(int roleType);
        void engLangType(int engLangType);

#pragma region overseas params
        //common
        void OstContextId(string contextId);
        void OstUid(string uid);
        void OstDeviceId(string deviceId);
        void OstDeviceImei(string deviceImei);
        void OstDeviceImsi(string deviceImsi);
        void OstDeviceMac(string deviceMac);
        void OstDeviceOther(string deviceOther);
        void OstNetType (string netType);
        void OstNetIsp(string netIsp);
        void OstAppVer(string appVer);
        void OstDid(string did);

        //business params
        void OstFormat(string format);
        void OstEncoding(string encoding);
        void OstDomain(string domain);
        void OstAccent(string accent);
        void OstRequestId(string requestId);
        void OstDwa(string dwa);
        void OstEos(int eos);
        void OstRf(string rf);
        void OstResId(string resId);
        void OstVto(int vto);
        void OstNunum(int nunum);
        void OstPptaw(int pptaw);
        void OstDyhotws(int dyhotws);
        void OstPersonalization(string key, string value);
        void OstSegMax(int segMax);
        void OstSegMin(int segMin);
        void OstSegWeight(float segWeight);
        void OstSpeexSize(int speexSize);
        void OstSpkdia(int spkdiar);
        void OstPgsnum(int pgsnum);
        void OstLanguageType(int languageType);
        void OstDhw(string dhw);
        void OstDhwMod(int dhwMod);
        void OstFeatureList(vector<string>& featureList);
        void OstRsgid(int rsgid);
        void OstRlang(int rlang);
        void OstPgsFlashFreq(int pgsFlashFreq);

        //data params
        void OstframeId(int frameId);
#pragma endregion overseas params

        void registerCallbacks(RtAsrCallbacks* cbs);

        int start(void* usrTag = nullptr);
        int write(const char* data, size_t len);
        //int writeEnd();
        int stop(bool immediate = false);

    private:
        class Impl;
        Impl* mImpl;
    };
}

#endif

