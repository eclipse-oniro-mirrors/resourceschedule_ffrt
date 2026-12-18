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
#include <cstdint>
#include <gtest/gtest.h>
#include "ffrt_inner.h"
#include "c/executor_task.h"
#include "../../common.h"

using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif
using namespace ffrt;

class TaskAttrTest : public testing::Test {
};

/*
 * 测试用例名称：ffrt_task_attr_set_timeout_normal_success
 * 测试用例描述：验证 timeout 设置后读取值正确
 * 预置条件：创建 task_attr
 * 操作步骤：设置 timeout 为 1000，读取 timeout
 * 预期结果：读取到 100ms 对应的 us 值
 */
HWTEST_F(TaskAttrTest, ffrt_task_attr_set_timeout_normal_success, TestSize.Level0)
{
    task_attr attr;
    attr.timeout(1000);
    EXPECT_EQ(ffrt_task_attr_get_timeout(&attr), 100 * 1000);
}

/*
 * 测试用例名称：ffrt_task_attr_set_timeout_max_truncated_success
 * 测试用例描述：验证超范围 timeout 被截断到上限
 * 预置条件：创建 task_attr
 * 操作步骤：设置 timeout 为 UINT64_MAX，读取 timeout
 * 预期结果：读取到 100 年对应的最大值
 */
HWTEST_F(TaskAttrTest, ffrt_task_attr_set_timeout_max_truncated_success, TestSize.Level1)
{
    constexpr uint64_t maxTimeoutUs = 1000000ULL * 100 * 60 * 60 * 24 * 365; // 100 year
    task_attr attr;
    attr.timeout(UINT64_MAX);
    EXPECT_EQ(ffrt_task_attr_get_timeout(&attr), maxTimeoutUs);
}

/*
 * 测试用例名称：ffrt_task_attr_set_timeout_below_min_fail
 * 测试用例描述：验证低于最小阈值的 timeout 不生效
 * 预置条件：创建 task_attr
 * 操作步骤：设置 timeout 为 500，读取 timeout
 * 预期结果：读取值不等于 500（被钳到最小阈值）
 */
HWTEST_F(TaskAttrTest, ffrt_task_attr_set_timeout_below_min_fail, TestSize.Level1)
{
    task_attr attr;
    attr.timeout(500);
    EXPECT_NE(ffrt_task_attr_get_timeout(&attr), 500);
}

/*
 * 测试用例名称：ffrt_task_attr_set_queue_priority_normal_success
 * 测试用例描述：验证队列优先级设置后读取值正确
 * 预置条件：创建 task_attr
 * 操作步骤：设置优先级为 1，读取优先级
 * 预期结果：读取到 1
 */
HWTEST_F(TaskAttrTest, ffrt_task_attr_set_queue_priority_normal_success, TestSize.Level0)
{
    task_attr attr;
    attr.priority(static_cast<ffrt_queue_priority_t>(1));
    EXPECT_EQ(ffrt_task_attr_get_queue_priority(&attr), 1);
}

/*
 * 测试用例名称：ffrt_task_attr_set_queue_priority_invalid_keep_previous
 * 测试用例描述：验证非法优先级不会覆盖已设置的有效值
 * 预置条件：创建 task_attr 并设置有效优先级 1
 * 操作步骤：设置非法优先级 6，读取优先级
 * 预期结果：读取到 1
 */
HWTEST_F(TaskAttrTest, ffrt_task_attr_set_queue_priority_invalid_keep_previous, TestSize.Level1)
{
    task_attr attr;
    attr.priority(static_cast<ffrt_queue_priority_t>(1));
    attr.priority(static_cast<ffrt_queue_priority_t>(6));
    EXPECT_EQ(ffrt_task_attr_get_queue_priority(&attr), 1);
}

/*
 * 测试用例名称：ffrt_task_attr_set_stack_size_normal_success
 * 测试用例描述：验证栈大小设置后读取值正确
 * 预置条件：创建 task_attr
 * 操作步骤：设置栈大小为 2MB，读取栈大小
 * 预期结果：读取到 2MB
 */
HWTEST_F(TaskAttrTest, ffrt_task_attr_set_stack_size_normal_success, TestSize.Level0)
{
    constexpr uint64_t stackSize = 2 * 1024 * 1024;
    task_attr attr;
    attr.stack_size(stackSize);
    EXPECT_EQ(ffrt_task_attr_get_stack_size(&attr), stackSize);
}

/*
 * 测试用例名称：ffrt_task_attr_get_stack_size_nullptr_zero
 * 测试用例描述：attr 为空时获取栈大小
 * 操作步骤：ffrt_task_attr_get_stack_size(nullptr)
 * 预期结果：返回 0
 */
HWTEST_F(TaskAttrTest, ffrt_task_attr_get_stack_size_nullptr_zero, TestSize.Level1)
{
    EXPECT_EQ(ffrt_task_attr_get_stack_size(nullptr), 0U);
}

/*
 * 测试用例名称：ffrt_task_attr_set_local_normal_success
 * 测试用例描述：验证 task local 标记设置后读取值正确
 * 预置条件：创建 task_attr
 * 操作步骤：设置 local 为 true，读取 local
 * 预期结果：读取到 true
 */
HWTEST_F(TaskAttrTest, ffrt_task_attr_set_local_normal_success, TestSize.Level0)
{
    task_attr attr;
    ffrt_task_attr_set_local(&attr, true);
    EXPECT_TRUE(ffrt_task_attr_get_local(&attr));
}

/*
 * 测试用例名称：ffrt_task_attr_get_local_nullptr_false
 * 测试用例描述：attr 为空时获取 local 标记
 * 操作步骤：ffrt_task_attr_get_local(nullptr)
 * 预期结果：返回 false
 */
HWTEST_F(TaskAttrTest, ffrt_task_attr_get_local_nullptr_false, TestSize.Level1)
{
    EXPECT_FALSE(ffrt_task_attr_get_local(nullptr));
}

/*
 * 测试用例名称：ffrt_task_attr_set_timeout_callback_normal_success
 * 测试用例描述：验证 timeout 回调设置后能够读取到
 * 预置条件：创建 task_attr
 * 操作步骤：设置 timeout 回调，读取回调指针
 * 预期结果：回调指针非空
 */
HWTEST_F(TaskAttrTest, ffrt_task_attr_set_timeout_callback_normal_success, TestSize.Level0)
{
    task_attr attr;
    attr.timeout_callback([] {});
    EXPECT_NE(ffrt_task_attr_get_timeout_callback(&attr), nullptr);
}