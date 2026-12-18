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
#include <unistd.h>
#include <functional>
#include <vector>
#include <gtest/gtest.h>
#include "ffrt_inner.h"
#include "tm/cpu_task.h"
#include "../../common.h"

using namespace std;
using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif
using namespace ffrt;

class TaskHandleTest : public testing::Test {
};

/*
 * 测试用例名称：ffrt_task_handle_inc_dec_ref_success
 * 测试用例描述：验证 task_handle 增/减引用计数后任务仍能正常执行
 * 预置条件：提交一个延时任务并拿到句柄
 * 操作步骤：读取引用计数，inc_ref 后再次读取，dec_ref 后再次读取，等待任务完成
 * 预期结果：引用计数按 2 -> 3 -> 2 变化，任务执行结果为 1
 */
HWTEST_F(TaskHandleTest, ffrt_task_handle_inc_dec_ref_success, TestSize.Level0)
{
    int result = 0;
    std::function<void()> onePlusFunc = [&result]() { result += 1; };
    ffrt::task_attr attr;
    attr.delay(10 * 1000); // 延迟 10ms，确保断言时任务尚未执行
    ffrt::task_handle handle = ffrt::submit_h(std::move(onePlusFunc), attr);
    auto task = static_cast<ffrt::CPUEUTask*>(static_cast<ffrt_task_handle_t>(handle));
    EXPECT_EQ(task->rc.load(), 2); // task 未执行完成时 task 与 handle 各计数一次
    ffrt_task_handle_inc_ref(handle);
    EXPECT_EQ(task->rc.load(), 3);
    ffrt_task_handle_dec_ref(handle);
    EXPECT_EQ(task->rc.load(), 2);
    ffrt::wait({handle});
    EXPECT_EQ(result, 1);
}

/*
 * 测试用例名称：ffrt_task_handle_copy_success
 * 测试用例描述：验证 task_handle 拷贝构造与拷贝赋值后引用计数正确
 * 预置条件：提交一个任务并等待其执行完成
 * 操作步骤：拷贝构造、拷贝赋值各生成一个句柄
 * 预期结果：引用计数按 1 -> 2 -> 3 变化，各句柄指向同一任务
 */
HWTEST_F(TaskHandleTest, ffrt_task_handle_copy_success, TestSize.Level0)
{
    std::function<void()> cb = []() { printf("callback\n"); };
    ffrt::task_handle handle = ffrt::submit_h(cb);
    ffrt::wait();

    auto task = static_cast<ffrt::CPUEUTask*>(static_cast<ffrt_task_handle_t>(handle));
    EXPECT_EQ(task->rc.load(), 1);

    ffrt::task_handle handle1 = handle; // 拷贝构造
    auto task1 = static_cast<ffrt::CPUEUTask*>(static_cast<ffrt_task_handle_t>(handle1));
    EXPECT_EQ(task, task1);
    EXPECT_EQ(task->rc.load(), 2);

    ffrt::task_handle handle2;
    handle2 = handle; // 拷贝赋值
    auto task2 = static_cast<ffrt::CPUEUTask*>(static_cast<ffrt_task_handle_t>(handle2));
    EXPECT_EQ(task, task2);
    EXPECT_EQ(task1->rc.load(), 3);

    ffrt_task_handle_destroy(handle1);
    ffrt_task_handle_destroy(handle2);
}