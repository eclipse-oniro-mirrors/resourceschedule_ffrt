/*
 * Copyright (c) 2025 Huawei Device Co., Ltd.
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include "util/white_list.h"
#include <atomic>
#include "internal_inc/osal.h"
#include "util/ffrt_facade.h"

namespace {
constexpr char CONF_FILEPATH[] = "/etc/ffrt/ffrt_whitelist.conf";
constexpr int INDENT_SPACE_NUM = 4;
constexpr int PROCESS_NAME_BUFFER_LENGTH = 1024;
// cached value of g_setThreadAttrMode
constexpr uint8_t SET_THREAD_ATTR_MODE_UNKNOWN = 0; // not cached yet
constexpr uint8_t SET_THREAD_ATTR_MODE_DEFAULT = 1; // SetThreadAttr disabled
constexpr uint8_t SET_THREAD_ATTR_MODE_ENABLED = 2; // SetThreadAttr enabled
std::atomic<uint8_t> g_setThreadAttrMode{SET_THREAD_ATTR_MODE_UNKNOWN};
}

namespace ffrt {

WhiteList::WhiteList()
{
    whiteListArray_.fill(-1);
    LoadFromFile();
}

WhiteList& WhiteList::GetInstance()
{
    static WhiteList instance;
    return instance;
}

bool WhiteList::IsEnabled(WhiteListKey key, bool defaultWhenAbnormal)
{
    if (FFRT_LIKELY(whitelistInited_)) {
        size_t idx = static_cast<size_t>(key);
        int val = (key != WhiteListKey::UNKNOWN) ? whiteListArray_[idx] : -1;
        return (val != -1) ? (val != 0) : defaultWhenAbnormal;
    }
    return IsEnabledSlowPath(key, defaultWhenAbnormal);
}

FFRT_NOINLINE bool WhiteList::IsEnabledSlowPath(WhiteListKey key, bool defaultWhenAbnormal)
{
    if (!ffrt::GetInitFlag()) {
        std::unique_lock lock(whitelistMutex_);
        size_t idx = static_cast<size_t>(key);
        int val = (key != WhiteListKey::UNKNOWN) ? whiteListArray_[idx] : -1;
        return (val != -1) ? (val != 0) : defaultWhenAbnormal;
    }
    std::lock_guard lock(whitelistMutex_);
    if (!whitelistInited_) {
        LoadFromFile();
        whitelistInited_ = true;
    }
    size_t idx = static_cast<size_t>(key);
    int val = (key != WhiteListKey::UNKNOWN) ? whiteListArray_[idx] : -1;
    return (val != -1) ? (val != 0) : defaultWhenAbnormal;
}

void WhiteList::LoadFromFile()
{
    whiteListArray_.fill(0);
    char processNameChar[PROCESS_NAME_BUFFER_LENGTH] {};
    GetProcessName(processNameChar, PROCESS_NAME_BUFFER_LENGTH);
    if (strlen(processNameChar) == 0) {
        FFRT_LOGW("Get process name failed.");
        return;
    }
    std::string processName = std::string(processNameChar);
#ifdef OHOS_STANDARD_SYSTEM
    std::string whiteProcess;
    std::ifstream file(CONF_FILEPATH);
    size_t sectionIndex = 0;
    if (file.is_open()) {
        while (std::getline(file, whiteProcess)) {
            if (whiteProcess.find("{") != std::string::npos) {
                whiteListArray_[sectionIndex] = false;
                continue;
            }
            if ((whiteProcess != "}" && whiteProcess != "") && sectionIndex < KEY_COUNT &&
                processName.find(whiteProcess.substr(INDENT_SPACE_NUM)) != std::string::npos) {
                whiteListArray_[sectionIndex] = true;
            } else if (whiteProcess == "}") {
                sectionIndex++;
            }
        }
    } else {
        FFRT_LOGW("white_list.conf does not exist or file permission denied");
    }
#else
    whiteListArray_[static_cast<size_t>(WhiteListKey::IsInSFFRTList)] = false;
    if (processName.find("zygote") != std::string::npos) {
        whiteListArray_[static_cast<size_t>(WhiteListKey::IsInSFFRTList)] = true;
    }
    if (processName.find("CameraDaemon") != std::string::npos) {
        whiteListArray_[static_cast<size_t>(WhiteListKey::SetThreadAttr)] = true;
    }
#endif // OHOS_STANDARD_SYSTEM
}

bool WhiteList::IsSetThreadAttrEnabled()
{
    uint8_t mode = g_setThreadAttrMode.load(std::memory_order_acquire);
    if (FFRT_LIKELY(mode != SET_THREAD_ATTR_MODE_UNKNOWN)) {
        return mode == SET_THREAD_ATTR_MODE_ENABLED;
    }
    return GetInstance().IsSetThreadAttrEnabledSlow();
}

FFRT_NOINLINE bool WhiteList::IsSetThreadAttrEnabledSlow()
{
    bool inited = whitelistInited_;
    bool enabled = IsEnabled(WhiteListKey::SetThreadAttr, false);
    if (inited) {
        g_setThreadAttrMode.store(enabled ? SET_THREAD_ATTR_MODE_ENABLED : SET_THREAD_ATTR_MODE_DEFAULT,
                                  std::memory_order_release);
    }
    return enabled;
}
} // namespace ffrt