#ifndef SC_TC_API_H
#define SC_TC_API_H

#include <string>
#include <vector>
#include "sc_type.h"
#include <memory>

using namespace std;

namespace SparkChain
{
    //黑白名单上传数据结构体
    typedef struct UploadInfo_
    {
        string whileList;       //白名单，非必传
        string blackList;       //黑名单，非必传
        string uid;             //自定义uid，必传
        string resId;           //自定义res_id，必传
    } UploadInfo;

    //黑白名单上传返回结果
    typedef struct UploadResult_
    {
        int code;
        string message;
        string sid;
    } UploadResult;

    class SPARKCHAIN_API TCInfo
    {
    public:
        virtual ~TCInfo(){}
        virtual int pos() = 0;
        virtual string cur() = 0;
        virtual string correct() = 0;
        virtual string description() = 0;
    };

    class SPARKCHAIN_API TextCorrectionResult
    {
    public:
        virtual ~TextCorrectionResult(){}
        virtual vector<TCInfo*> blackList() = 0;
        virtual vector<TCInfo*> pol() = 0;
        virtual vector<TCInfo*> tChar() = 0;
        virtual vector<TCInfo*> word() = 0;
        virtual vector<TCInfo*> redund() = 0;
        virtual vector<TCInfo*> miss() = 0;
        virtual vector<TCInfo*> order() = 0;
        virtual vector<TCInfo*> depai() = 0;
        virtual vector<TCInfo*> punc() = 0;
        virtual vector<TCInfo*> idm() = 0;
        virtual vector<TCInfo*> org() = 0;
        virtual vector<TCInfo*> leader() = 0;
        virtual vector<TCInfo*> number() = 0;
        virtual vector<TCInfo*> addr() = 0;
        virtual vector<TCInfo*> name() = 0;
        virtual vector<TCInfo*> grammarPc() = 0;
    };

    class SPARKCHAIN_API TCResult
    {
    public:
        virtual ~TCResult(){}
        virtual string sid() = 0;
        virtual string strResult() = 0;
        virtual TextCorrectionResult* textCorrectionResult() = 0;
    };

    class SPARKCHAIN_API TCError
    {
    public:
        virtual string sid() = 0;
        virtual int code() = 0;
        virtual string errMsg() = 0;
    };

    class SPARKCHAIN_API TCCallbacks
    {
    public:
        virtual void onResult(TCResult* result, void* usrTag) = 0;
        virtual void onError(TCError* error, void* usrTag) = 0;
    };

    class SPARKCHAIN_API TextCorretion
    {
    public:
        TextCorretion();
        TextCorretion(string resId, string uid);
        ~TextCorretion();

        void registerCallbacks(TCCallbacks* cbs);

        void resId(string resId);
        void uid(string uid);

        int arun(string txt, void* usrTag = nullptr);
        int upload(UploadInfo* uploadInfo, UploadResult* uploadResult);

    private:
        class Impl;
        Impl* mImpl;
    };
}

#endif

