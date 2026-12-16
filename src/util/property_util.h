/*
 * Copyright (c) 2026 Huawei Device Co., Ltd.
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

#ifndef __FFRT_PROPERTY_UTIL_H__
#define __FFRT_PROPERTY_UTIL_H__

#include <dlfcn.h>
#include "internal_inc/osal.h"
#include "dfx/log/ffrt_log_api.h"

namespace ffrt {

class LibbegetutilAdapter {
public:
    ~LibbegetutilAdapter()
    {
        if (!UnLoad()) {
            FFRT_LOGD("Failed to unload the library in destructor.");
        }
    }

private:
    static constexpr const char* BEGETUTIL_LIB_PATH = "libbegetutil.z.so";

    using GetParameterType = int (*)(const char *, const char *, char *, uint32_t);
    GetParameterType GetParameter = nullptr;

    LibbegetutilAdapter()
    {
        if (!Load()) {
            FFRT_LOGD("Failed to load the library in constructor.");
        }
    }

    bool Load()
    {
        if (handle != nullptr) {
            FFRT_LOGD("handle exits");
            return true;
        }

        handle = dlopen(BEGETUTIL_LIB_PATH, RTLD_NOW | RTLD_LOCAL | RTLD_NODELETE);
        if (handle == nullptr) {
            FFRT_LOGE("load so[%s] fail: %s", BEGETUTIL_LIB_PATH, dlerror());
            return false;
        }

        GetParameter = reinterpret_cast<GetParameterType>(dlsym(handle, "GetParameter"));
        if (GetParameter == nullptr) {
            FFRT_LOGE("load func from %s failed", BEGETUTIL_LIB_PATH);
            return false;
        }
        return true;
    }

    bool UnLoad()
    {
        if (handle != nullptr) {
            if (dlclose(handle) != 0) {
                FFRT_LOGE("Failed to close the handle.");
                return false;
            }
            handle = nullptr;
            return true;
        }
        return true;
    }

    void* handle = nullptr;

    friend class FFRTFacade;
};

} // namespace ffrt

#endif