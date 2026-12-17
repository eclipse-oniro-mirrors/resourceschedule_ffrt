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
#include "util/ffrt_facade.h"

#include <thread>
#include <climits>

#define private public
#define protect public
#include "sched/interval.h"
#include "sched/frame_interval.h"
#include "sched/load_tracking.h"
#undef private
#undef protect
#include "../../common.h"

using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif
using namespace ffrt;

class IntervalTest : public testing::Test {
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
 * 测试用例名称：deadline_test
 * 测试用例描述：Deadline 时间单位换算与剩余时间计算
 * 预置条件：无
 * 操作步骤：构造 Deadline(0) 后更新到 1000us 与 1000000ns，休眠后读取剩余时间
 * 预期结果：各单位换算正确，休眠 1001ms 后剩余 1ns
 */
HWTEST_F(IntervalTest, deadline_test, TestSize.Level0)
{
    Deadline dl(0);
    EXPECT_EQ(dl.ToNs(), 1);
    EXPECT_EQ(dl.ToUs(), 1);
    EXPECT_EQ(dl.ToMs(), 1);

    dl.Update(1000);
    EXPECT_EQ(dl.ToNs(), 1000000);
    EXPECT_EQ(dl.ToUs(), 1000);
    EXPECT_EQ(dl.ToMs(), 1);

    dl.Update(1000000);
    EXPECT_NE(dl.LeftNs(), 1);

    std::this_thread::sleep_for(std::chrono::milliseconds(1001));

    EXPECT_EQ(dl.LeftNs(), 1);
}

/*
 * 测试用例名称：simple_load_predictor_test
 * 测试用例描述：SimpleLoadPredictor 负载预测
 * 预置条件：无
 * 操作步骤：按预设表逐项 UpdateLoad 并比对 GetPredictLoad，最后 Clear
 * 预期结果：预测值与预期表一致，Clear 后为 0
 */
HWTEST_F(IntervalTest, simple_load_predictor_test, TestSize.Level0)
{
    std::initializer_list<std::pair<int, int>> table = {
        {10, 10},
        {100, 100},
        {300, 300},
        {50, 300},
        {3000, 3000},
        {900, 3000},
        {30, 900},
        {200, 836},
        {0, 826},
        {5000, 5000},
        {10240, 10240},
        {25600, 25600},
        {40, 25600},
        {300, 8236},
        {50, 7246},
    };

    SimpleLoadPredictor lp;
    for (auto& it : table) {
        lp.UpdateLoad(it.first);
        EXPECT_EQ(lp.GetPredictLoad(), it.second);
    }

    lp.Clear();
    EXPECT_EQ(lp.GetPredictLoad(), 0);
}

/*
 * 测试用例名称：interval_basic_test
 * 测试用例描述：DefaultInterval 基本流程
 * 预置条件：无
 * 操作步骤：Begin、End 后再次 Begin，Update(50)、CheckPoint 再 End
 * 预期结果：Begin 返回 0，流程不崩溃
 */
HWTEST_F(IntervalTest, interval_basic_test, TestSize.Level0)
{
    DefaultInterval interval = DefaultInterval(100, QoS(static_cast<int>(qos_deadline_request)));
    int ret = interval.Begin();
    EXPECT_EQ(ret, 0);
    interval.End();

    ret = interval.Begin();
    interval.Update(50);

    EXPECT_EQ(ret, 0);
    usleep(10);
    interval.CheckPoint();
    interval.End();
}

/*
 * 测试用例名称：interval_join_test
 * 测试用例描述：DefaultInterval 的 Join/Leave
 * 预置条件：无
 * 操作步骤：Begin 后 Join、Leave 再 End
 * 预期结果：Begin 返回 0，流程正常结束
 */
HWTEST_F(IntervalTest, interval_join_test, TestSize.Level0)
{
    DefaultInterval interval = DefaultInterval(100, QoS(static_cast<int>(qos_deadline_request)));
    int ret = interval.Begin();
    EXPECT_EQ(ret, 0);

    interval.Join();
    interval.Leave();

    interval.End();
}

/*
 * 测试用例名称：interval_begin_exception_test
 * 测试用例描述：DefaultInterval 重复 Begin
 * 预置条件：无
 * 操作步骤：未 End 时再次 Begin，End 后再次 Begin
 * 预期结果：重复 Begin 返回 -1，End 后 Begin 返回 0
 */
HWTEST_F(IntervalTest, interval_begin_exception_test, TestSize.Level0)
{
    // 上一次 interval 未结束时再次 begin
    DefaultInterval interval = DefaultInterval(100, QoS(static_cast<int>(qos_deadline_request)));
    int ret = interval.Begin();
    EXPECT_EQ(ret, 0);
    ret = interval.Begin();
    EXPECT_EQ(ret, -1);
    interval.End();
    ret = interval.Begin();
    EXPECT_EQ(ret, 0);
    interval.End();
}

/*
 * 测试用例名称：interval_end_exception_test
 * 测试用例描述：DefaultInterval 未 Begin 时调用其它接口
 * 预置条件：无
 * 操作步骤：Begin 前调用 Update/CheckPoint/End，再 Begin
 * 预期结果：后续 Begin 返回 0
 */
HWTEST_F(IntervalTest, interval_end_exception_test, TestSize.Level0)
{
    // 未 begin 时调用 interval 的其它接口
    DefaultInterval interval = DefaultInterval(100, QoS(static_cast<int>(qos_deadline_request)));

    interval.Update(50);
    interval.CheckPoint();
    interval.End();

    int ret = interval.Begin();
    EXPECT_EQ(ret, 0);
    interval.End();
}

/*
 * 测试用例名称：fInterval_basic_test
 * 测试用例描述：FrameInterval 基本流程
 * 预置条件：无
 * 操作步骤：Begin、End 后再次 Begin，Update(50)、CheckPoint 再 End
 * 预期结果：Begin 返回 0，流程不崩溃
 */
HWTEST_F(IntervalTest, fInterval_basic_test, TestSize.Level0)
{
    FrameInterval interval = FrameInterval(100, QoS(static_cast<int>(qos_user_interactive)));
    int ret = interval.Begin();
    EXPECT_EQ(ret, 0);
    interval.End();

    ret = interval.Begin();
    interval.Update(50);

    EXPECT_EQ(ret, 0);
    usleep(10);
    interval.CheckPoint();
    interval.End();
}

/*
 * 测试用例名称：fInterval_join_test
 * 测试用例描述：FrameInterval 的 Join/Leave
 * 预置条件：无
 * 操作步骤：Begin 后 Join、Leave 再 End
 * 预期结果：Begin 返回 0，流程正常结束
 */
HWTEST_F(IntervalTest, fInterval_join_test, TestSize.Level0)
{
    FrameInterval interval = FrameInterval(100, QoS(static_cast<int>(qos_user_interactive)));
    int ret = interval.Begin();
    EXPECT_EQ(ret, 0);

    interval.Join();
    interval.Leave();

    interval.End();
}

/*
 * 测试用例名称：fInterval_repeat_begin_exception_test
 * 测试用例描述：FrameInterval 重复 Begin
 * 预置条件：无
 * 操作步骤：未 End 时再次 Begin，End 后再次 Begin
 * 预期结果：重复 Begin 返回 -1，End 后 Begin 返回 0
 */
HWTEST_F(IntervalTest, fInterval_repeat_begin_exception_test, TestSize.Level0)
{
    // 上一次 interval 未结束时再次 begin
    FrameInterval interval = FrameInterval(100, QoS(static_cast<int>(qos_user_interactive)));
    int ret = interval.Begin();
    EXPECT_EQ(ret, 0);
    ret = interval.Begin();
    EXPECT_EQ(ret, -1);
    interval.End();
    ret = interval.Begin();
    EXPECT_EQ(ret, 0);
    interval.End();
}

/*
 * 测试用例名称：fInterval_function_before_begin_exception_test
 * 测试用例描述：FrameInterval 未 Begin 时调用其它接口
 * 预置条件：无
 * 操作步骤：Begin 前调用 Update/CheckPoint/End，再 Begin
 * 预期结果：后续 Begin 返回 0
 */
HWTEST_F(IntervalTest, fInterval_function_before_begin_exception_test, TestSize.Level0)
{
    // 未 begin 时调用 interval 的其它接口
    FrameInterval interval = FrameInterval(100, QoS(static_cast<int>(qos_user_interactive)));

    interval.Update(50);
    interval.CheckPoint();
    interval.End();

    int ret = interval.Begin();
    EXPECT_EQ(ret, 0);
    interval.End();
}

/*
 * 测试用例名称：loadPredict_basic_test
 * 测试用例描述：IntervalLoadPredictor 总负载统计
 * 预置条件：无
 * 操作步骤：连续更新总负载 100/200/300 后读取
 * 预期结果：总负载为历史最大值 300
 */
HWTEST_F(IntervalTest, loadPredict_basic_test, TestSize.Level0)
{
    IntervalLoadPredictor lp;

    lp.UpdateTotalLoad(100);
    lp.UpdateTotalLoad(200);
    lp.UpdateTotalLoad(300);

    uint64_t load = lp.GetTotalLoad();
    // 取平均值与最近两次负载中的最大值
    EXPECT_EQ(load, 300);
}

/*
 * 测试用例名称：update_task_test
 * 测试用例描述：FrameInterval 任务切换状态更新
 * 预置条件：无
 * 操作步骤：Begin 后按 BEGIN/END 等状态更新 TaskSwitchState
 * 预期结果：接口调用不崩溃且状态更新成功
 */
HWTEST_F(IntervalTest, update_task_test, TestSize.Level0)
{
    FrameInterval interval = FrameInterval(100, QoS(static_cast<int>(qos_user_interactive)));
    int ret = interval.Begin();
    EXPECT_EQ(ret, 0);

    TaskSwitchState state = TaskSwitchState::BEGIN;

    interval.UpdateTaskSwitch(state);
    state = TaskSwitchState::UPDATE;
    interval.UpdateTaskSwitch(state);
    state = TaskSwitchState::END;
    interval.UpdateTaskSwitch(state);
}