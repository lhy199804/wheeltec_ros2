#ifndef _PPT_API_H
#define _PPT_API_H

#include <string>
#include <vector>
#include "sc_type.h"
#include <memory>
using namespace std;

namespace SparkChain {

    class SPARKCHAIN_API PPTTheme {
    public:
        virtual ~PPTTheme() {}

    public:
        virtual string key() = 0;
        virtual string name() = 0;
        virtual string thumbnail() = 0;
    };

    class SPARKCHAIN_API PPTInfo {
    public:
        virtual ~PPTInfo() {}
        virtual string coverImgSrc() = 0;
        virtual string title() = 0;
        virtual string subtitle() = 0;
        virtual string pptUrl() = 0;
        virtual string pptId() = 0;
        virtual string outline() = 0;
        virtual vector<PPTTheme*> theme() = 0;
    };

    class SPARKCHAIN_API PPTResult {
    public:
        virtual ~PPTResult(){}
        virtual string sid() = 0;
        virtual PPTInfo* pptInfo() = 0;
        virtual int process() = 0;
    };

    class SPARKCHAIN_API PPTError {
    public:
        virtual string sid() = 0;
        virtual int code() = 0;
        virtual string errMsg() = 0;
    };

    class SPARKCHAIN_API PPTCallbacks {
    public:
        virtual void onResult(PPTResult* result, void* usrTag) = 0;
        virtual void onError(PPTError* error, void* usrTag) = 0;
    };

    class SPARKCHAIN_API PPT {
    public:
        PPT();
        ~PPT();

        void registerCallbacks(PPTCallbacks* cbs);

        void createModel(string createModel);
        void theme(string theme);
        void businessId(string businessId);
        void author(string author);
        void isCardNote(bool isCardNote);

        int pptFromTextAsync(string query, void* usrTag = nullptr);
        int pptOutlineCreatAsync(string query, void* usrTag = nullptr);
        int pptFromSidAndOutlineAsync(string sid, string outline, void* usrTag = nullptr);
        int pptFromOutlineAsync(string query, string outline, void* usrTag = nullptr);
        int pptGetTopicListAsync(void* usrTag = nullptr);
        int pptGetResultAsync(string sid, void* usrTag = nullptr);

    private:
        class Impl;
        Impl* mImpl;
    };
}

#endif

