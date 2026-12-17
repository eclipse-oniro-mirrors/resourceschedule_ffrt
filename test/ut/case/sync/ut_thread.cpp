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
#include <atomic>
#include <utility>
#include <gtest/gtest.h>
#include "cpp/thread.h"
#include "ffrt_inner.h"
#include "../../common.h"

using namespace ffrt;
using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif

class ThreadTest : public testing::Test {
};

/*
 * 测试用例名称：ffrt_thread_create_join_success
 * 测试用例描述：验证线程创建后 join 等待任务执行完成
 * 预置条件：无
 * 操作步骤：创建线程并 join，join 后再次读取 joinable
 * 预期结果：线程可 join，执行计数为 1，join 后不可再 join
 */
HWTEST_F(ThreadTest, ffrt_thread_create_join_success, TestSize.Level0)
{
    int executed = 0;
    ffrt::thread thread([&executed] { executed++; });
    EXPECT_TRUE(thread.joinable());
    thread.join();
    EXPECT_FALSE(thread.joinable());
    EXPECT_EQ(executed, 1);
}

/*
 * 测试用例名称：ffrt_thread_detach_success
 * 测试用例描述：验证线程 detach 后任务仍能执行完成
 * 预置条件：无
 * 操作步骤：创建线程后 detach，等待全部任务完成
 * 预期结果：detach 后线程不可 join，任务执行计数为 1
 */
HWTEST_F(ThreadTest, ffrt_thread_detach_success, TestSize.Level0)
{
    std::atomic<int> executed {0};
    ffrt::thread thread([&executed] { executed++; });
    thread.detach();
    EXPECT_FALSE(thread.joinable());
    ffrt::wait();
    EXPECT_EQ(executed.load(), 1);
}

/*
 * 测试用例名称：ffrt_thread_default_construct_not_joinable
 * 测试用例描述：验证默认构造与移出后的线程不可 join
 * 预置条件：无
 * 操作步骤：默认构造线程并检查 joinable；移动构造后再次检查；对默认线程 detach
 * 预期结果：默认构造与移出后的线程均不可 join，detach 不崩溃
 */
HWTEST_F(ThreadTest, ffrt_thread_default_construct_not_joinable, TestSize.Level0)
{
    ffrt::thread empty;
    EXPECT_FALSE(empty.joinable());
    empty.detach();

    int executed = 0;
    ffrt::thread thread([&executed] { executed++; });
    ffrt::thread moved(std::move(thread));
    EXPECT_FALSE(thread.joinable());
    EXPECT_TRUE(moved.joinable());
    moved.join();
    EXPECT_EQ(executed, 1);
}