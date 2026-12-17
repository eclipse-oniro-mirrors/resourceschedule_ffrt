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
#include "ffrt_inner.h"
#include "../../common.h"

using namespace ffrt;

using namespace std;
using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif

class MutexTest : public testing::Test {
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
 * 测试用例名称：try_lock_test
 * 测试用例描述：验证互斥锁 try_lock 的加解锁语义
 * 预置条件：无
 * 操作步骤：已加锁时 try_lock，解锁后再 try_lock
 * 预期结果：已加锁时返回 0（失败），解锁后返回 1（成功）
 */
HWTEST_F(MutexTest, try_lock_test, TestSize.Level0)
{
    int val = -1;
    ffrt::mutex lock;
    lock.lock();
    val = lock.try_lock();
    EXPECT_EQ(val, 0);
    lock.unlock();
    val = lock.try_lock();
    EXPECT_EQ(val, 1);
    lock.unlock();
}

/*
 * 测试用例名称：lock_stress_test
 * 测试用例描述：多任务并发加锁的计数正确性
 * 预置条件：无
 * 操作步骤：10 个任务各加锁 10 次，主线程再加锁 10 次
 * 预期结果：累计计数为 110
 */
HWTEST_F(MutexTest, lock_stress_test, TestSize.Level0)
{
    // 触发 ffrt 懒初始化
    ffrt::submit([&]() {}, {}, {});
    ffrt::wait();

    const int N = 10;
    const int M = 10;
    const int J = 10;
    ffrt::mutex lock;
    int acc = 0;
    for (int i = 0; i < N; ++i) {
        ffrt::submit(
            [&]() {
                for (int j = 0; j < M; ++j) {
                    lock.lock();
                    acc++;
                    lock.unlock();
                }
            },
            {}, {});
    }

    for (int j = 0; j < J; ++j) {
        lock.lock();
        acc++;
        lock.unlock();
    }

    ffrt::wait();
    EXPECT_EQ(acc, (M * N + J));
}