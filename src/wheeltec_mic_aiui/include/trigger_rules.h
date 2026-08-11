#ifndef TRIGGER_RULES_H_
#define TRIGGER_RULES_H_

#include <string>
#include <vector>

namespace trigger_rules {

// text 包含 patterns 中任意一个非空子串则返回 true(用于固定话术快速路径)
inline bool containsAny(const std::string& text,
                        const std::vector<std::string>& patterns) {
    for (const auto& p : patterns) {
        if (!p.empty() && text.find(p) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace trigger_rules

#endif  // TRIGGER_RULES_H_
