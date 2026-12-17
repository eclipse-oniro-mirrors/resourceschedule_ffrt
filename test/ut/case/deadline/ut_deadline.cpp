/*
 * Copyright (c) 2023 Huawei Device Co., Ltd.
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
#include <thread>
#include "c/deadline.h"
#include "sched/interval.h"
#include "sched/sched_deadline.h"
#include "tm/cpu_task.h"
#include "../../common.h"

using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif
using namespace ffrt;

class DeadlineTest : public testing::Test {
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
 * 测试用例名称：interval_deadline_test
 * 测试用例描述：验证 qos interval 的创建、开始、更新、结束与销毁流程
 * 预置条件：无
 * 操作步骤：创建 interval 并 begin，end 后再次 begin，更新周期为 50 后 end 并销毁
 * 预期结果：两次 begin 均返回 0，流程正常结束
 */
HWTEST_F(DeadlineTest, interval_deadline_test, TestSize.Level0)
{
    auto it = qos_interval_create(100, static_cast<int>(ffrt::qos_user_interactive));
    int ret = qos_interval_begin(it);
    EXPECT_EQ(ret, 0);

    qos_interval_end(it);

    ret = qos_interval_begin(it);
    EXPECT_EQ(ret, 0);

    qos_interval_update(it, 50);
    qos_interval_end(it);
    qos_interval_destroy(it);
}

/*
 * 测试用例名称：interval_join_test
 * 测试用例描述：验证 interval 在 join/leave 后仍能正常结束
 * 预置条件：创建并 begin 一个 interval
 * 操作步骤：join、leave 后 end 并销毁
 * 预期结果：begin 返回 0，接口调用不崩溃
 */
HWTEST_F(DeadlineTest, interval_join_test, TestSize.Level0)
{
    auto it = qos_interval_create(100, static_cast<int>(ffrt::qos_user_interactive));
    int ret = qos_interval_begin(it);
    EXPECT_EQ(ret, 0);

    qos_interval_join(it);
    qos_interval_leave(it);

    qos_interval_end(it);
    qos_interval_destroy(it);
}

/*
 * 测试用例名称：interval_repeat_begin_exception_test
 * 测试用例描述：验证重复 begin 同一 interval 时被拒绝
 * 预置条件：创建并 begin 一个 interval
 * 操作步骤：再次 begin；end 后第三次 begin
 * 预期结果：重复 begin 返回 -1，end 后 begin 恢复返回 0
 */
HWTEST_F(DeadlineTest, interval_repeat_begin_exception_test, TestSize.Level1)
{
    auto it = qos_interval_create(100, static_cast<int>(ffrt::qos_user_interactive));
    int ret = qos_interval_begin(it);
    EXPECT_EQ(ret, 0);

    ret = qos_interval_begin(it);
    EXPECT_EQ(ret, -1);

    qos_interval_end(it);

    ret = qos_interval_begin(it);
    EXPECT_EQ(ret, 0);
    qos_interval_destroy(it);
}

/*
 * 测试用例名称：interval_function_before_begin_exception_test
 * 测试用例描述：验证未 begin 时调用 update/end 不会影响后续 begin
 * 预置条件：仅创建 interval
 * 操作步骤：先调用 update 与 end，再调用 begin
 * 预期结果：后续 begin 返回 0，流程正常
 */
HWTEST_F(DeadlineTest, interval_function_before_begin_exception_test, TestSize.Level1)
{
    auto it = qos_interval_create(100, static_cast<int>(ffrt::qos_user_interactive));

    qos_interval_update(it, 50);
    qos_interval_end(it);

    int ret = qos_interval_begin(it);
    EXPECT_EQ(ret, 0);

    qos_interval_end(it);
    qos_interval_destroy(it);
}

/*
 * 测试用例名称：interval_create_failed_exception_test
 * 测试用例描述：验证使用 qos_default 创建的 interval 无法 begin
 * 预置条件：使用 ffrt::qos_default 创建 interval
 * 操作步骤：update、end 后调用 begin，再 join/leave、end 并销毁
 * 预期结果：begin 返回 -1，其余接口调用不崩溃
 */
HWTEST_F(DeadlineTest, interval_create_failed_exception_test, TestSize.Level1)
{
    auto it = qos_interval_create(100, static_cast<int>(ffrt::qos_default));

    qos_interval_update(it, 50);
    qos_interval_end(it);

    int ret = qos_interval_begin(it);
    EXPECT_EQ(ret, -1);

    qos_interval_join(it);
    qos_interval_leave(it);

    qos_interval_end(it);
    qos_interval_destroy(it);
}

/*
 * 测试用例名称：sched_deadline_test
 * 测试用例描述：验证 TaskLoadTracking 在当前任务上下文上的负载统计
 * 预置条件：当前线程存在执行上下文
 * 操作步骤：Begin/End 后读取任务负载
 * 预期结果：负载值为 0
 */
HWTEST_F(DeadlineTest, sched_deadline_test, TestSize.Level0)
{
    auto ctx = static_cast<CoTask*>(ExecuteCtx::Cur()->task);
    TaskLoadTracking::Begin(ctx);
    TaskLoadTracking::End(ctx);

    uint64_t load = TaskLoadTracking::GetLoad(ctx);
    EXPECT_EQ(load, 0);
}

