#ifndef SC_FEATURE_API_H
#define SC_FEATURE_API_H

#include <string>
#include <vector>
#include <map>
#include <memory>
#include "sc_type.h"

using namespace std;

namespace SparkChain {

class SPARKCHAIN_API FeatureResult {
public:
    virtual ~FeatureResult();
    virtual string featureId() const = 0;
};

class SPARKCHAIN_API FeatureError {
public:
    virtual ~FeatureError();
    virtual int code() const = 0;
    virtual string message() const = 0;
};

class SPARKCHAIN_API FeatureCallbacks {
public:
    virtual ~FeatureCallbacks();
    virtual void onResult(const FeatureResult* result, void* usrTag) = 0;
    virtual void onError(const FeatureError* error, void* usrTag) = 0;
};

class SPARKCHAIN_API Feature {
public:
    Feature();
    ~Feature();


    int featureRegister(const char *audioData, size_t len, string audioType, string uid, void *usrTag = nullptr);
    int featureUpdate(const char *audioData, size_t len, string audioType, string featureId, void *usrTag = nullptr);
    int featureDelete(string featureIds, void *usrTag = nullptr);           //多个声纹以逗号隔开

    void registerCallbacks(FeatureCallbacks* cbs);

private:
    class Impl;
    shared_ptr<Impl> mImpl;
    
};

}

#endif