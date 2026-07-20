#ifndef SC_VC_H
#define SC_VC_H

#include <iostream>
#include <vector>
#include <string>
#include "sc_type.h"
#include <memory>

using namespace std;

namespace SparkChain
{
    class SPARKCHAIN_API TextSeg
    {
    public:
        virtual ~TextSeg() {}
        virtual int segId() = 0;
        virtual string segText() = 0;
        virtual string segTextLan() = 0;
        virtual int segSize() = 0;
    };

    class SPARKCHAIN_API VCResult
    {
    public:
        virtual ~VCResult() {}
        virtual string key() = 0;
        virtual string rawResult() = 0;
        virtual string token() = 0;
        virtual string taskId() = 0;
        virtual vector<TextSeg*> textSegs() = 0;
        virtual int status() = 0;
        virtual string assetId() = 0;
        virtual const char *audio() = 0;
        virtual size_t len() = 0;
        
    };

    class SPARKCHAIN_API VCError
    {
    public:
        virtual ~VCError() {}
        virtual int code() = 0;
        virtual string key() = 0;
        virtual string message() = 0;
        virtual string sid() = 0;
    };

    class SPARKCHAIN_API VCCallbacks 
    {
    public:
        virtual void onResult(VCResult* result, void* usrTag) = 0;
        virtual void onError(VCError * error, void* usrTag) = 0;
        virtual void onProcess(double dltotal, double dlnow, double ultotal, double ulnow, void* usrTag) = 0;
    };



    class SPARKCHAIN_API VC
    {
    public:
        VC();
        ~VC();

        void registerCallbacks(VCCallbacks* cbs);

        // mode=0: voice clone, mode=1: voice clone tts
        void setParams(int mode, string key, const char* value);
        void setParams(int mode, string key, int value);
        void setParams(int mode, string key, bool value);

        void mosRatio(float ratio);

        int vcGetToken(void* usrTag=nullptr);
        int vcGetTraninText(string token, long textId = 5001,void* usrTag=nullptr);
        int vcTaskAdd(string token, void* usrTag=nullptr);
        int vcSubmitWithAudio(string token, string audioPath, string taskId, int textSegId = 0, long textId = 5001, void *usrTag=nullptr);
        int vcAddAudioUrl(string token, string audioUrl, string taskId, int textSegId = 0, long textId = 5001, void *usrTag=nullptr);
        int vcSubmitTask(string token, string taskId, void* usrTag=nullptr);
        int vcGetProcess(string token, string taskId, void* usrTag=nullptr);

        int vcTTS(string resourceId, string text, string audioEncoding, int status=2, int seq=0, void* usrTag=nullptr);

    private:
        class Impl;
        shared_ptr<Impl> mImpl;
    };
}

#endif
