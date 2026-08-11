# 预设动作指令(语音触发,执行器按 action_name 执行)
string action_name    # 动作名:grab_apple / pass_water / sort_workpiece / wave ...
string[] params       # 可选参数,默认空
int32 duration_ms     # 期望执行时长(ms),0 = 立即执行
