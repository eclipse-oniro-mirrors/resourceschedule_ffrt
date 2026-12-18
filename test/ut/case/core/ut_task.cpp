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
#include <csignal>
#include <unistd.h>
#include <functional>
#include <memory>
#include <vector>
#include <gtest/gtest.h>
#include "ffrt_inner.h"
#include "cpp/condition_variable.h"
#include "cpp/mutex.h"
#include "dfx/log/ffrt_log_api.h"
#include "../../common.h"
#include "../../common/util.h"
#include "sched/execute_ctx.h"
#include "tm/scpu_task.h"
#include "tm/cpu_task.h"
#include "tm/queue_task.h"
#include "core/task_wrapper.h"
#include "util/ffrt_facade.h"
#include "c/executor_task.h"
#include "c/task_ext.h"

using namespace std;
using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif
using namespace ffrt;

class TaskTest : public testing::Test {
};

/*
 * 测试用例名称：ffrt_scpu_task_inherit_parent_qos_success
 * 测试用例描述：验证子任务在 qos_inherit 时继承父任务 QoS
 * 预置条件：构造带 qos_user_interactive 的父任务
 * 操作步骤：以父任务创建子任务并设置 qos_inherit
 * 预期结果：子任务 QoS 为父任务的 qos_user_interactive
 */
HWTEST_F(TaskTest, ffrt_scpu_task_inherit_parent_qos_success, TestSize.Level0)
{
    task_attr_private attr;
    attr.qos_ = qos_user_interactive;
    auto task1 = std::make_unique<SCPUEUTask>(&attr, nullptr, 0);
    auto task2 = std::make_unique<SCPUEUTask>(nullptr, task1.get(), 0);
    QoS qos = QoS(static_cast<int>(qos_inherit));
    task2->SetQos(qos);

    EXPECT_EQ(task2->qos_, static_cast<int>(qos_user_interactive));
}

/*
 * 测试用例名称：ffrt_task_block_wake_type_success
 * 测试用例描述：验证任务 Block/Wake 时任务状态的迁移
 * 预置条件：构造根任务与带父任务的子任务
 * 操作步骤：分别在根任务、普通子任务、legacy 模式下调用 Block，再调用 Wake
 * 预期结果：Block 后任务进入对应的阻塞状态，Wake 后回到执行状态
 */
HWTEST_F(TaskTest, ffrt_task_block_wake_type_success, TestSize.Level0)
{
    auto task = std::make_unique<SCPUEUTask>(nullptr, nullptr, 0);

    // 根任务：Block 进入线程阻塞状态
    EXPECT_EQ(task->Block(), BlockType::BLOCK_THREAD);
    EXPECT_EQ(task->curStatus.load(), TaskStatus::THREAD_BLOCK);

    auto parent = std::make_unique<SCPUEUTask>(nullptr, nullptr, 0);
    task->parent = parent.get();
    task->SetStatus<TaskStatus::EXECUTING>();

    // 普通子任务：协程模式下进入协程阻塞状态
    auto expectedBlockType = USE_COROUTINE ? BlockType::BLOCK_COROUTINE : BlockType::BLOCK_THREAD;
    auto expectedStatus = USE_COROUTINE ? TaskStatus::COROUTINE_BLOCK : TaskStatus::THREAD_BLOCK;
    EXPECT_EQ(task->Block(), expectedBlockType);
    EXPECT_EQ(task->curStatus.load(), expectedStatus);

    // Wake 后回到执行状态
    task->Wake();
    EXPECT_EQ(task->curStatus.load(), TaskStatus::EXECUTING);

    // legacy 模式：强制进入线程阻塞状态
    task->legacyCountNum++;
    EXPECT_EQ(task->Block(), BlockType::BLOCK_THREAD);
    EXPECT_EQ(task->curStatus.load(), TaskStatus::THREAD_BLOCK);
    task->Wake();
    EXPECT_EQ(task->curStatus.load(), TaskStatus::EXECUTING);

    // 退出 legacy 模式后恢复协程阻塞状态
    task->legacyCountNum--;
    EXPECT_EQ(task->Block(), expectedBlockType);
    EXPECT_EQ(task->curStatus.load(), expectedStatus);
    task->Wake();
}

/*
 * 测试用例名称：ffrt_skip_blocked_task_success
 * 测试用例描述：被依赖阻塞的任务在开始执行前被 skip，之后不会被执行
 * 预置条件：提交一个长时间占用 worker 的阻塞任务 blocker
 * 操作步骤：提交依赖 blocker 的 victim，skip victim，再释放 blocker 并等待全部完成
 * 预期结果：skip 返回成功，victim 的执行计数保持 0
 */
HWTEST_F(TaskTest, ffrt_skip_blocked_task_success, TestSize.Level0)
{
    ffrt::mutex blockerMutex;
    ffrt::condition_variable blockerCond;
    bool released = false;
    std::atomic<int> executed {0};
    auto blocker = ffrt::submit_h([&] {
        std::unique_lock<ffrt::mutex> lock(blockerMutex);
        blockerCond.wait(lock, [&released] { return released; });
    });
    auto victim = ffrt::submit_h([&executed] { executed++; }, {blocker}, {});
    EXPECT_EQ(ffrt::skip(victim), 0);
    {
        std::unique_lock<ffrt::mutex> lock(blockerMutex);
        released = true;
    }
    blockerCond.notify_all();
    ffrt::wait();
    EXPECT_EQ(executed.load(), 0);
}

/*
 * 测试用例名称：ffrt_get_cur_task_success
 * 测试用例描述：测试ffrt_get_cur_task接口
 * 预置条件：提交ffrt任务
 * 操作步骤  ：1.在ffrt任务中调用ffrt_get_cur_task接口
 *             2.在非ffrt任务中调用ffrt_get_cur_task接口
 * 预期结果  ：1.返回的task地址不为空
 *           ：2.返回的task地址不为空
 */
HWTEST_F(TaskTest, ffrt_get_cur_task_success, TestSize.Level0)
{
    std::atomic<void*> taskInTask {nullptr};
    auto handle = ffrt::submit_h([&taskInTask] {
        taskInTask = ffrt_get_cur_task();
    });
    ffrt::wait();

    EXPECT_EQ(taskInTask.load(), static_cast<void*>(static_cast<ffrt_task_handle_t>(handle)));
    EXPECT_EQ(ffrt_get_cur_task(), nullptr);
}

/*
 * 测试用例名称：ffrt_this_task_get_qos_success
 * 测试用例描述：测试ffrt_this_task_get_qos接口
 * 预置条件：提交qos=3的ffrt任务
 * 操作步骤：在ffrt任务中调用ffrt_this_task_get_qos接口
 * 预期结果：ffrt_this_task_get_qos返回值=3
 */
HWTEST_F(TaskTest, ffrt_this_task_get_qos_success, TestSize.Level0)
{
    ffrt_qos_t qos = 0;
    ffrt::submit([&] {
        qos = ffrt_this_task_get_qos();
    }, ffrt::task_attr().qos(ffrt_qos_user_initiated));
    ffrt::wait();
    EXPECT_EQ(qos, ffrt::QoS(ffrt_qos_user_initiated)());
}

/*
 * 测试用例名称：ffrt_submit_nullptr_handle_success
 * 测试用例描述：验证以空 task_handle 作为输入依赖时任务仍能执行
 * 预置条件：创建一个值为空的 task_handle
 * 操作步骤：以该空句柄作为输入依赖提交任务并等待
 * 预期结果：任务正常执行，执行计数为 1
 */
HWTEST_F(TaskTest, ffrt_submit_nullptr_handle_success, TestSize.Level0)
{
    int x = 0;
    ffrt::task_handle handle = nullptr;
    ffrt::submit([&] { x++; }, {handle}, {});
    ffrt::wait();
    EXPECT_EQ(x, 1);
}

/*
 * 测试用例名称：ffrt_submit_h_base_and_handle_get_id_success
 * 测试用例描述：验证 submit_h 返回的句柄具有有效的任务 id
 * 预置条件：无
 * 操作步骤：提交任务，读取句柄 id 并等待完成后读取句柄 id
 * 预期结果：等待前句柄 id 非 0，任务正常完成
 */
HWTEST_F(TaskTest, ffrt_submit_h_base_and_handle_get_id_success, TestSize.Level1)
{
    ffrt::task_handle handle = ffrt::submit_h([] {});
    EXPECT_NE(ffrt_task_handle_get_id(static_cast<ffrt_task_handle_t>(handle)), 0U);
    ffrt::wait({handle});
}

/*
 * 测试用例名称：ffrt_task_handle_get_id_nullptr_zero
 * 测试用例描述：句柄为空时获取任务 id
 * 操作步骤：ffrt_task_handle_get_id(nullptr)
 * 预期结果：返回 0
 */
HWTEST_F(TaskTest, ffrt_task_handle_get_id_nullptr_zero, TestSize.Level1)
{
    EXPECT_EQ(ffrt_task_handle_get_id(nullptr), 0U);
}

namespace {
std::atomic<pthread_t> g_workerTid {0};
std::atomic<uint64_t> g_taskIdInTask {0};
std::atomic<uint64_t> g_idInHandler {0};
std::atomic<uint64_t> g_cachedInHandler {0};

void CachedIdSignalHandler(int)
{
    g_idInHandler = ffrt_this_task_get_id();
    g_cachedInHandler = ffrt_get_cur_cached_task_id();
}
} // namespace

/*
 * 测试用例名称：ffrt_get_cur_cached_task_id_diff_from_this_task_get_id
 * 测试用例描述：任务结束后在 worker 线程上抓取维测信息，cached 仍能取到上一次执行的任务 id
 * 预置条件    ：任务中记录执行线程 tid 与任务 id
 * 操作步骤    ：任务结束后通过信号在同一个 worker 线程上执行处理函数，分别调用两个接口
 * 预期结果    ：this_task_get_id 返回 0，cached 返回上一次执行的任务 id
 */
HWTEST_F(TaskTest, ffrt_get_cur_cached_task_id_diff_from_this_task_get_id, TestSize.Level0)
{
    struct sigaction action {};
    struct sigaction oldAction {};
    action.sa_handler = CachedIdSignalHandler;
    sigemptyset(&action.sa_mask);
    ASSERT_EQ(sigaction(SIGUSR2, &action, &oldAction), 0);
    ffrt::submit([] {
        g_workerTid = pthread_self();
        g_taskIdInTask = ffrt_this_task_get_id();
    });
    ffrt::wait();
    ASSERT_NE(g_taskIdInTask.load(), 0U);

    ASSERT_EQ(pthread_kill(g_workerTid.load(), SIGUSR2), 0);
    for (int i = 0; i < 100 && g_cachedInHandler.load() == 0; i++) {
        usleep(1000);
    }
    EXPECT_EQ(g_idInHandler.load(), 0U);
    EXPECT_EQ(g_cachedInHandler.load(), g_taskIdInTask.load());
    EXPECT_EQ(sigaction(SIGUSR2, &oldAction, nullptr), 0);
}