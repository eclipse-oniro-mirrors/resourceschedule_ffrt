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

#include <gtest/gtest.h>
#include <chrono>
#include "c/condition_variable.h"
#include "ffrt_inner.h"
#include "../../common.h"

using namespace ffrt;
using namespace std;
using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif

class CVTest : public testing::Test {
protected:
    static void SetUpTestCase()
    {
    }

    static void TearDownTestCase()
    {
    }

    void SetUp() override
    {
    }

    void TearDown() override
    {
    }
};

/*
 * 测试用例名称：ffrt_cond_wait_for_ffrt_thread
 * 测试用例描述：在 ffrt 任务中使用条件变量等待超时
 * 预置条件：无
 * 操作步骤：提交一个任务，任务内 wait_for 100ms
 * 预期结果：wait_for 返回 timeout
 */
HWTEST_F(CVTest, ffrt_cond_wait_for_ffrt_thread, TestSize.Level0)
{
    ffrt::condition_variable cond;
    ffrt::mutex lock_;
    ffrt::cv_status status;

    ffrt::submit(
        [&]() {
            std::unique_lock lck(lock_);
            status = cond.wait_for(lck, 100ms);
            EXPECT_EQ(status, ffrt::cv_status::timeout);
        },
        {}, {});

    ffrt::wait();
}

/*
 * 测试用例名称：ffrt_cond_wait_for_thread
 * 测试用例描述：在非任务线程中使用条件变量等待超时
 * 预置条件：无
 * 操作步骤：主线程 wait_for 100ms
 * 预期结果：wait_for 返回 timeout
 */
HWTEST_F(CVTest, ffrt_cond_wait_for_thread, TestSize.Level0)
{
    ffrt::condition_variable cond;
    ffrt::mutex lock_;
    ffrt::cv_status status;

    std::unique_lock lck(lock_);
    status = cond.wait_for(lck, 100ms);
    EXPECT_EQ(status, ffrt::cv_status::timeout);
}

/*
 * 测试用例名称：ffrt_cond_nullptr_fail
 * 测试用例描述：条件变量接口对空指针入参的容错
 * 预置条件：无
 * 操作步骤：以 nullptr 调用 init/signal/broadcast/wait/timedwait/destroy
 * 预期结果：带返回值的接口返回 ffrt_error_inval，其余接口不崩溃
 */
HWTEST_F(CVTest, ffrt_cond_nullptr_fail, TestSize.Level0)
{
    int ret = 0;

    ret = ffrt_cond_init(nullptr, nullptr);
    EXPECT_NE(ret, 0);
    ret = ffrt_cond_signal(nullptr);
    EXPECT_NE(ret, 0);
    ret = ffrt_cond_broadcast(nullptr);
    EXPECT_NE(ret, 0);
    ret = ffrt_cond_wait(nullptr, nullptr);
    EXPECT_NE(ret, 0);
    ret = ffrt_cond_timedwait(nullptr, nullptr, nullptr);
    EXPECT_NE(ret, 0);
    ffrt_cond_destroy(nullptr);

    ffrt_cond_t cond;
    ffrt_cond_init(&cond, nullptr);
    EXPECT_EQ(ffrt_cond_wait(&cond, nullptr), ffrt_error_inval);
    EXPECT_EQ(ffrt_cond_timedwait(&cond, nullptr, nullptr), ffrt_error_inval);
}