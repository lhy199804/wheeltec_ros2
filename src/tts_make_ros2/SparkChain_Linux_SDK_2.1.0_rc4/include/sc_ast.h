#ifndef SC_AST_API_H
#define SC_AST_API_H

#include <string>
#include <map>
#include <vector>
#include <memory>
#include "sc_type.h"

using namespace std;

namespace SparkChain
{

    class SPARKCHAIN_API ASTTransResult
    {
    public:
        virtual ~ASTTransResult() {}
        virtual string src() = 0;
        virtual string dst() = 0;
        virtual string from() = 0;
        virtual string to() = 0;
        virtual int type() = 0;
        virtual bool end() = 0;
        virtual string isOver() = 0;
        virtual string isFinal() = 0;
        virtual string dst_fixed_part() = 0;
    };

    class SPARKCHAIN_API ASTTtsResult
    {
    public:
        virtual ~ASTTtsResult() {}
        virtual int status() = 0;
        virtual const char * audio() const = 0;
        virtual size_t len() const = 0;
        virtual string engine() = 0;
        virtual string lang() = 0;
        virtual string rawResult() = 0;
    };

    class SPARKCHAIN_API ASTHotwordsResult
    {
    public:
        virtual ~ASTHotwordsResult() {}
        virtual int hotWordId() = 0;
        virtual string hotWord() = 0;
        virtual string sid() = 0;
        virtual string engineUid() = 0;
        virtual string resId() = 0;
        virtual string lang() = 0;
    };

    class SPARKCHAIN_API ASTVoicePrintResult
    {
    public:
        virtual ~ASTVoicePrintResult() {}
        virtual string sid() = 0;
        virtual string featureId() = 0;
        virtual int status() = 0;
        virtual string delFailIds() = 0;
    };

    class SPARKCHAIN_API ASTResult
    {
    public:
        virtual ~ASTResult() {}
        virtual string contextId() = 0;
        virtual string sessionId() = 0;
        virtual string resType() = 0;
        virtual int status() = 0;
        virtual int isEnd() = 0;
        virtual string data() = 0;
        virtual string rawResult() = 0;

        virtual ASTTransResult* transResult() = 0;
        virtual ASTTtsResult* ttsResult() = 0;
        virtual ASTHotwordsResult* hotwordsResult() = 0;
        virtual ASTVoicePrintResult* voicePrintResult() = 0;
        virtual string transReplaceWordId() = 0;
        virtual string replaceListId() = 0;
        virtual string replaceListSid() = 0;
    };

    class SPARKCHAIN_API ASTError
    {
    public:
        virtual ~ASTError() {}
        virtual string code() = 0;
        virtual string sid() = 0;
        virtual string fnType() = 0;
        virtual string detail() = 0;
        virtual string desc() = 0;
        virtual string normal() = 0;
        virtual string resType() = 0;
    };

    class SPARKCHAIN_API ASTCallbacks
    {
    public:
        virtual void onResult(ASTResult *result, void *usrTag) = 0;
        virtual void onError(ASTError *error, void *usrTag) = 0;
    };

    class SPARKCHAIN_API AST
    {
    public:
        AST();
        AST(const REGION_TYPE regionType);
        ~AST();

        void setParams(string key, const char *value);
        void setParams(string key, int value);
        void setParams(string key, bool value);

        void registerCallbacks(ASTCallbacks *cbs);

        int start(string lang, string audio_encode, int samplerate, void *usrTag = nullptr);
        int write(const char *data, size_t len);
        int stop(bool immediate = false);

        int setHotwords(string hotwords);       //热词之间以英文逗号隔开
        int setTransLists(const map<string, string>& transLists);
        int setReplaceWords(const map<string, string>& replaceWords);

        int uploadHotwords(string hotwordsFile, void *usrTag = nullptr);
        int updateHotwords(string hotwordsFile, int hotwordId, void *usrTag = nullptr);
        int queryHotwords(int hotwordId, void *usrTag = nullptr);

        int uploadTransLists(string from, string to, const map<string,string>& transLists, void *usrTag = nullptr);

        int uploadReplaceList(const map<string,string>& replaceList, void *usrTag = nullptr);
        int deleteReplaceList(string replaceListId, void *usrTag = nullptr);

        int registerVoicePrint(const char *audioData, size_t audioLen, string audioType, void *usrTag = nullptr);
        int updateVoicePrint(const char *audioData, size_t audioLen, string audioType, string featureId, void *usrTag = nullptr);
        int deleteVoicePrint(const vector<string>& featureIds, void *usrTag = nullptr);

    private:
        class Impl;
        shared_ptr<Impl> mImpl;
    };
}

#endif