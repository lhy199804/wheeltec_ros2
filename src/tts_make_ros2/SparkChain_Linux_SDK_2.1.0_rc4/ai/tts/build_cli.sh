#!/bin/bash
# 编译 online_tts_cli
cd "$(dirname "$0")"
g++ -std=c++11 -I ../../include ./online_tts_cli.cpp -o online_tts_cli -L../../libs -lSparkChain -ldl -lpthread
if [ $? -eq 0 ]; then
    echo "编译成功: $(pwd)/online_tts_cli"
else
    echo "编译失败"
    exit 1
fi
