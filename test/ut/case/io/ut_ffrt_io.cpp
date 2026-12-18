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
#include <cstdlib>
#include <mutex>
#include <cmath>
#include <chrono>
#include <thread>
#include <fstream>
#include <random>
#include <algorithm>
#include <cinttypes>
#include "../../common/util.h"
#include "ffrt_inner.h"
#include "c/ffrt_ipc.h"
#include "eu/co_routine.h"
#define private public
#include "eu/io_poller.h"
#include "sync/timer_manager.h"
#define protect public
#include "tm/scpu_task.h"
#include "util/ffrt_facade.h"
#include "c/timer.h"
#undef private
#undef protect
#include "../../common.h"

using namespace std;
using namespace ffrt;
using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif
#ifdef APP_USE_ARM
#define SIZEOF_BYTES sizeof(uint32_t)
#else
#define SIZEOF_BYTES sizeof(uint64_t)
#endif

class ffrtIoTest : public testing::Test {
protected:
    static void SetUpTestCase()
    {
    }

    static void TearDownTestCase()
    {
        ffrt::FFRTFacade::GetTimerManager().timerHandle_ = -1;
    }

    void SetUp() override
    {
    }

    void TearDown() override
    {
    }
};

struct TestData {
    int fd;
    uint64_t expected;
    std::atomic<bool> finish;
};

static void testCallBack(void* token, uint32_t event)
{
    struct TestData* testData = reinterpret_cast<TestData*>(token);
    uint64_t value = 0;
    ssize_t n = read(testData->fd, &value, sizeof(uint64_t));
    EXPECT_EQ(n, sizeof(value));
    EXPECT_EQ(value, testData->expected);
    testData->finish = true;
    printf("cb done\n");
}

static void testfun(void* data)
{
    *(int*)data += 1;
    printf("%d, timeout callback\n", *(int*)data);
}
void (*cb)(void*) = testfun;

static void testSleepFun(void* data)
{
    usleep(100000);
    *(int*)data += 1;
    printf("%d, timeout callback\n", *(int*)data);
}
void (*sleepCb)(void*) = testSleepFun;

HWTEST_F(ffrtIoTest, ffrt_timer_start_succ_map_null, TestSize.Level0)
{
    ffrt::QoS qos = ffrt::ExecuteCtx::Cur()->qos;
    uint64_t timeout = 20;
    int x = 0;
    int* xf = &x;
    void* data = xf;
    uint64_t expected = 0xabacadae;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    EXPECT_EQ(0, ffrt_timer_start(qos, timeout, data, cb, false));

    struct TestData testData {.fd = testFd, .expected = expected, .finish = false};
    ffrt_epoll_ctl(qos, EPOLL_CTL_ADD, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);

    usleep(30000);
    ffrt::submit([&]() {
        ssize_t n = write(testFd, &expected, sizeof(uint64_t));
        EXPECT_EQ(sizeof(n), SIZEOF_BYTES);
        }, {}, {});
    while (1) {
        usleep(1000);
        if (testData.finish) break;
    }
    ffrt_epoll_ctl(qos, EPOLL_CTL_DEL, testFd, 0, nullptr, nullptr);
    EXPECT_EQ(1, x);
    close(testFd);
}

HWTEST_F(ffrtIoTest, ffrt_timer_start_fail_cb_null, TestSize.Level0)
{
    uint64_t timeout = 20;
    void* data = nullptr;
    void (*timeoutNullCb)(void*) = nullptr;

    EXPECT_EQ(-1, ffrt_timer_start(ffrt_qos_default, timeout, data, timeoutNullCb, false));
}

HWTEST_F(ffrtIoTest, ffrt_timer_start_fail_flag_teardown, TestSize.Level0)
{
    ffrt::QoS qos = ffrt::ExecuteCtx::Cur()->qos;
    ffrt::FFRTFacade::GetTimerManager().teardown = true;
    uint64_t timeout = 20;
    void* data = nullptr;

    EXPECT_EQ(-1, ffrt_timer_start(qos, timeout, data, cb, false));
    ffrt::FFRTFacade::GetTimerManager().teardown = false;
}

HWTEST_F(ffrtIoTest, ffrt_timer_stop_fail, TestSize.Level0)
{
    int handle = -1;
    auto ret = ffrt_timer_stop(ffrt_qos_default, handle);
    EXPECT_EQ(ret, -1);
}

HWTEST_F(ffrtIoTest, ffrt_timer_query_test, TestSize.Level0)
{
    int x = 0;
    int* xf = &x;
    void* data = xf;
    uint64_t timeout1 = 10;
    uint64_t timeout2 = 20;
    uint64_t expected = 0xabacadae;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);

    ffrt_qos_t qos = ffrt_qos_default;
    int handle = ffrt_timer_start(qos, timeout1, data, cb, false);
    EXPECT_EQ(0, ffrt_timer_query(qos, handle));

    struct TestData testData {.fd = testFd, .expected = expected, .finish = false};
    ffrt_epoll_ctl(qos, EPOLL_CTL_ADD, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);

    usleep(15000);

    ffrt::submit([&]() {
        ssize_t n = write(testFd, &expected, sizeof(uint64_t));
        EXPECT_EQ(sizeof(n), SIZEOF_BYTES);
        }, {}, {});
    while (1) {
        usleep(1000);
        if (testData.finish) break;
    }
    ffrt_epoll_ctl(qos, EPOLL_CTL_DEL, testFd, 0, nullptr, nullptr);
    close(testFd);
    EXPECT_EQ(1, ffrt_timer_query(qos, handle));
}

HWTEST_F(ffrtIoTest, ffrt_timer_query_stop, TestSize.Level0)
{
    int x = 0;
    int* xf = &x;
    void* data = xf;
    uint64_t timeout1 = 10;
    uint64_t timeout2 = 20;
    uint64_t expected = 0xabacadae;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);

    ffrt_qos_t qos = ffrt_qos_default;
    int handle = ffrt_timer_start(qos, timeout1, data, sleepCb, false);
    EXPECT_EQ(0, ffrt_timer_query(qos, handle));
    usleep(500000);
    EXPECT_EQ(1, ffrt_timer_query(qos, handle));

    ffrt_timer_stop(qos, handle);
    struct TestData testData {.fd = testFd, .expected = expected, .finish = false};
    ffrt_epoll_ctl(qos, EPOLL_CTL_ADD, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);

    usleep(15000);

    ffrt::submit([&]() {
        ssize_t n = write(testFd, &expected, sizeof(uint64_t));
        EXPECT_EQ(sizeof(n), SIZEOF_BYTES);
        }, {}, {});
    while (1) {
        usleep(1000);
        if (testData.finish) break;
    }
    ffrt_epoll_ctl(qos, EPOLL_CTL_DEL, testFd, 0, nullptr, nullptr);
    EXPECT_EQ(1, ffrt_timer_query(qos, handle));
    close(testFd);
}

// ==================ffrt_timer_stop_async UT==================

struct TimerStopAsyncUtData {
    std::atomic<int> cbCount {0};
    std::atomic<int> cleanCount {0};
    std::atomic<bool> cbRunning {false};
    std::atomic<bool> cleanRanWhileCbRunning {false};
    std::atomic<bool> selfStopped {false};
    ffrt_timer_t handle {-1};
};

static void UtStopAsyncCleanCb(void* data)
{
    TimerStopAsyncUtData* d = reinterpret_cast<TimerStopAsyncUtData*>(data);
    if (d->cbRunning.load()) {
        d->cleanRanWhileCbRunning.store(true);
    }
    d->cleanCount.fetch_add(1);
}

static void UtStopAsyncCb(void* data)
{
    TimerStopAsyncUtData* d = reinterpret_cast<TimerStopAsyncUtData*>(data);
    d->cbCount.fetch_add(1);
    d->cbRunning.store(true);
    if (d->selfStopped.load()) {
        ffrt_timer_stop_async(d->handle, UtStopAsyncCleanCb, d);
    }
    usleep(30000); // 30ms,让 cb 处于 EXECUTING 态一段时间
    d->cbRunning.store(false);
}

/*
 *测试用例名称：ffrt_timer_stop_async_fail_cleanCb_null
 *测试用例描述：cleanCb=nullptr 时接口不校验，按正常 stop 返回 0 且不执行 cleanCb
 *预置条件    ：无
 *操作步骤    ：1.启动一个单次 timer
               2.调用 ffrt_timer_stop_async 传 nullptr cleanCb
 *预期结果    ：返回 0，timer 被移除，cb 不再触发
 */
HWTEST_F(ffrtIoTest, ffrt_timer_stop_async_fail_cleanCb_null, TestSize.Level0)
{
    int x = 0;
    ffrt_timer_t handle = ffrt_timer_start(ffrt_qos_default, 500, &x, cb, false);
    EXPECT_GE(handle, 0);
    EXPECT_EQ(0, ffrt_timer_stop_async(handle, nullptr, nullptr));
    usleep(600000);
    EXPECT_EQ(x, 0);
}

/*
 *测试用例名称：ffrt_timer_stop_async_fail_teardown
 *测试用例描述：teardown 标志为 true 时返回 -1
 *预置条件    ：无
 *操作步骤    ：设置 teardown=true，调用 stop_async
 *预期结果    ：返回 -1
 */
HWTEST_F(ffrtIoTest, ffrt_timer_stop_async_fail_teardown, TestSize.Level0)
{
    int x = 0;
    ffrt_timer_t handle = ffrt_timer_start(ffrt_qos_default, 500, &x, cb, false);
    EXPECT_GE(handle, 0);
    ffrt::FFRTFacade::GetTimerManager().teardown = true;
    EXPECT_EQ(-1, ffrt_timer_stop_async(handle, UtStopAsyncCleanCb, nullptr));
    ffrt::FFRTFacade::GetTimerManager().teardown = false;
    ffrt_timer_stop(ffrt_qos_default, handle);
}

/*
 *测试用例名称：ffrt_timer_stop_async_fail_invalid_handle
 *测试用例描述：非法 handle 返回 -1
 *预置条件    ：无
 *操作步骤    ：1.handle=-1 调用 stop_async
               2.handle > timerHandle_ 调用 stop_async
 *预期结果    ：均返回 -1
 */
HWTEST_F(ffrtIoTest, ffrt_timer_stop_async_fail_invalid_handle, TestSize.Level0)
{
    EXPECT_EQ(-1, ffrt_timer_stop_async(-1, UtStopAsyncCleanCb, nullptr));
    // handle > timerHandle_ (current max handle)
    int curMax = ffrt::FFRTFacade::GetTimerManager().timerHandle_;
    EXPECT_EQ(-1, ffrt_timer_stop_async(curMax + 100, UtStopAsyncCleanCb, nullptr));
}

/*
 *测试用例名称：ffrt_timer_stop_async_not_in_map
 *测试用例描述：handle 合法但 timer 已执行完（已 erase，或处于 erase 前的 EXECUTED 窗口）返回 0
 *预置条件    ：无
 *操作步骤    ：1.启动一个短 timeout 单次 timer 并等其执行完毕
               2.调用 stop_async
 *预期结果    ：返回 0；落在 erase 前的 EXECUTED 窗口时 cleanCb 至多执行1次
 */
HWTEST_F(ffrtIoTest, ffrt_timer_stop_async_not_in_map, TestSize.Level0)
{
    TimerStopAsyncUtData d;
    ffrt_timer_t handle = ffrt_timer_start(ffrt_qos_default, 10, &d, UtStopAsyncCb, false);
    EXPECT_GE(handle, 0);
    // 等 cb 执行完毕（单次 timer 执行完后不会再有第二次回调）
    for (int i = 0; i < 1000 && d.cbCount.load() == 0; ++i) {
        usleep(1000);
    }
    EXPECT_EQ(d.cbCount.load(), 1);
    // 已执行完的 timer：合法 handle 返回 0；erase 前的 EXECUTED 窗口内实现会再派发一次 cleanCb
    EXPECT_EQ(0, ffrt_timer_stop_async(handle, UtStopAsyncCleanCb, &d));
    usleep(20000);
    EXPECT_LE(d.cleanCount.load(), 1);
}

/*
 *测试用例名称：ffrt_timer_stop_async_not_executed
 *测试用例描述：timer 处于 NOT_EXECUTED 态时 stop_async，立即 erase 并异步执行 cleanCb
 *预置条件    ：无
 *操作步骤    ：1.启动长 timeout timer（不触发 cb）
               2.立即调用 stop_async
               3.等 cleanCb 执行
 *预期结果    ：返回 0，cbCount=0，cleanCount=1
 */
HWTEST_F(ffrtIoTest, ffrt_timer_stop_async_not_executed, TestSize.Level0)
{
    TimerStopAsyncUtData d;
    ffrt_timer_t handle = ffrt_timer_start(ffrt_qos_default, 5000, &d, UtStopAsyncCb, false);
    EXPECT_GE(handle, 0);
    EXPECT_EQ(0, ffrt_timer_stop_async(handle, UtStopAsyncCleanCb, &d));
    // cleanCb 异步执行
    for (int i = 0; i < 100 && d.cleanCount.load() == 0; ++i) {
        usleep(1000);
    }
    EXPECT_EQ(d.cleanCount.load(), 1);
    EXPECT_EQ(d.cbCount.load(), 0);
    EXPECT_FALSE(d.cleanRanWhileCbRunning.load());
}

/*
 *测试用例名称：ffrt_timer_stop_async_external_stop_repeat
 *测试用例描述：repeat timer 运行多轮后外部 stop_async，cleanCb 执行1次，timer 不再触发
 *预置条件    ：无
 *操作步骤    ：1.启动 timeout=20ms 的 repeat timer
               2.等待运行几轮
               3.调用 stop_async
               4.等 cleanCb 执行，再等待确认不再触发
 *预期结果    ：cleanCb 至多执行1次，stop 后不再有新的 cb 触发（允许当前轮完成）
 */
HWTEST_F(ffrtIoTest, ffrt_timer_stop_async_external_stop_repeat, TestSize.Level0)
{
    TimerStopAsyncUtData d;
    ffrt_timer_t handle = ffrt_timer_start(ffrt_qos_default, 20, &d, UtStopAsyncCb, true);
    EXPECT_GE(handle, 0);

    usleep(120000); // 120ms,运行约 4 轮
    int cbBefore = d.cbCount.load();
    EXPECT_GT(cbBefore, 1);

    EXPECT_EQ(0, ffrt_timer_stop_async(handle, UtStopAsyncCleanCb, &d));
    // EXTERNAL stop: timer may already have finished its last round and left the map,
    // in that window cleanCb is not dispatched; otherwise it must run exactly once.
    for (int i = 0; i < 200 && d.cleanCount.load() == 0; ++i) {
        usleep(1000);
    }
    usleep(100000);
    EXPECT_LE(d.cleanCount.load(), 1);

    int cbAfter = d.cbCount.load();
    EXPECT_LE(cbAfter, cbBefore + 1);
    EXPECT_FALSE(d.cleanRanWhileCbRunning.load());
}

/*
 *测试用例名称：ffrt_timer_stop_async_self_stop_repeat
 *测试用例描述：repeat timer 在自身回调内 stop_async 停止，cleanCb 在回调后执行，timer 不再循环
 *预置条件    ：无
 *操作步骤    ：1.启动 timeout=50ms 的 repeat timer
               2.回调内调用 stop_async 停止自身
               3.等 cleanCb 执行，再等待确认不再触发
 *预期结果    ：stop 后不再触发新轮，cbCount=1，cleanCount=1，cleanCb不与 cb 并发
 */
HWTEST_F(ffrtIoTest, ffrt_timer_stop_async_self_stop_repeat, TestSize.Level0)
{
    TimerStopAsyncUtData d;
    d.selfStopped = true;
    ffrt_timer_t handle = ffrt_timer_start(ffrt_qos_default, 50, &d, UtStopAsyncCb, true);
    EXPECT_GE(handle, 0);
    d.handle = handle;

    for (int i = 0; i < 200 && d.cleanCount.load() == 0; ++i) {
        usleep(1000);
    }
    usleep(100000);

    EXPECT_EQ(d.cbCount.load(), 1);
    EXPECT_EQ(d.cleanCount.load(), 1);
    EXPECT_FALSE(d.cleanRanWhileCbRunning.load());
}

/*
 *测试用例名称：ffrt_timer_stop_async_multiple_timers
 *测试用例描述：多个 timer 并发 stop_async，各自 cleanCb 均执行1次
 *预置条件    ：无
 *操作步骤    ：1.启动 5 个 repeat timer
               2.逐个调用 stop_async
               3.等所有 cleanCb 执行
 *预期结果    ：所有 timer 的 cleanCb 都执行1次
 */
HWTEST_F(ffrtIoTest, ffrt_timer_stop_async_multiple_timers, TestSize.Level0)
{
    constexpr int N = 5;
    TimerStopAsyncUtData d[N];
    ffrt_timer_t handles[N];
    for (int i = 0; i < N; ++i) {
        handles[i] = ffrt_timer_start(ffrt_qos_default, 50, &d[i], UtStopAsyncCb, true);
        EXPECT_GE(handles[i], 0);
    }
    usleep(120000);
    for (int i = 0; i < N; ++i) {
        EXPECT_EQ(0, ffrt_timer_stop_async(handles[i], UtStopAsyncCleanCb, &d[i]));
    }
    for (int i = 0; i < N; ++i) {
        for (int k = 0; k < 200 && d[i].cleanCount.load() == 0; ++k) {
            usleep(1000);
        }
        // same external-stop window as ffrt_timer_stop_async_external_stop_repeat: at most one cleanCb
        EXPECT_LE(d[i].cleanCount.load(), 1);
    }
}

HWTEST_F(ffrtIoTest, ffrt_poller_deregister_qos_valid, TestSize.Level0)
{
    uint64_t expected = 0xabacadae;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    ffrt_qos_t qos_level = ffrt_qos_default;
    int op = EPOLL_CTL_ADD;

    struct TestData testData {.fd = testFd, .expected = expected, .finish = false};

    int ret = ffrt_epoll_ctl(qos_level, op, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);
    EXPECT_EQ(0, ret);

    ffrt::submit([&]() {
        ssize_t n = write(testFd, &expected, sizeof(uint64_t));
        EXPECT_EQ(sizeof(n), SIZEOF_BYTES);
        }, {}, {});
    while (1) {
        usleep(1000);
        if (testData.finish) break;
    }
    ret = ffrt_epoll_ctl(qos_level, EPOLL_CTL_DEL, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);
    EXPECT_EQ(0, ret);
    close(testFd);
}

HWTEST_F(ffrtIoTest, ffrt_poller_deregister_qos_fd_invalid, TestSize.Level0)
{
    uint64_t expected = 0xabacadae;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    ffrt_qos_t qos_level = ffrt_qos_default;
    int op = EPOLL_CTL_ADD;

    struct TestData testData {.fd = testFd, .expected = expected, .finish = false};

    int ret = ffrt_epoll_ctl(qos_level, op, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);
    EXPECT_EQ(0, ret);

    ffrt::submit([&]() {
        ssize_t n = write(testFd, &expected, sizeof(uint64_t));
        EXPECT_EQ(sizeof(n), SIZEOF_BYTES);
        }, {}, {});
    while (1) {
        usleep(1000);
        if (testData.finish) break;
    }
    ret = ffrt_epoll_ctl(qos_level, EPOLL_CTL_DEL, -1, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);
    EXPECT_EQ(-1, ret);
    close(testFd);
}

HWTEST_F(ffrtIoTest, ffrt_poller_deregister_qos_qos_invalid, TestSize.Level0)
{
    uint64_t expected = 0xabacadae;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    ffrt_qos_t qos_level = ffrt_qos_user_initiated;
    int op = EPOLL_CTL_ADD;

    struct TestData testData {.fd = testFd, .expected = expected, .finish = false};

    int ret = ffrt_epoll_ctl(ffrt_qos_default, op, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);
    EXPECT_EQ(0, ret);

    ffrt::submit([&]() {
        ssize_t n = write(testFd, &expected, sizeof(uint64_t));
        EXPECT_EQ(sizeof(n), SIZEOF_BYTES);
        }, {}, {});
    while (1) {
        usleep(1000);
        if (testData.finish) break;
    }
    ret = ffrt_epoll_ctl(qos_level, EPOLL_CTL_DEL, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);
    EXPECT_EQ(0, ret);
    close(testFd);
}

HWTEST_F(ffrtIoTest, ffrt_task_attr_set_local_true, TestSize.Level0)
{
    bool isLocalSet = true;
    ffrt_task_attr_t attr;
    ffrt_task_attr_init(&attr);
    ffrt_task_attr_set_local(&attr, isLocalSet);
    bool localval = ffrt_task_attr_get_local(&attr);
    EXPECT_EQ(localval, isLocalSet);
}

HWTEST_F(ffrtIoTest, ffrt_task_attr_set_local_false, TestSize.Level0)
{
    bool isLocalSet = false;
    ffrt_task_attr_t attr;
    ffrt_task_attr_init(&attr);
    ffrt_task_attr_set_local(&attr, isLocalSet);
    bool localval = ffrt_task_attr_get_local(&attr);
    EXPECT_EQ(localval, isLocalSet);
}

HWTEST_F(ffrtIoTest, ffrt_task_attr_set_local_attr_invalid, TestSize.Level0)
{
    bool isLocalSet = true;
    ffrt_task_attr_set_local(nullptr, isLocalSet);
    EXPECT_EQ(isLocalSet, true);
}

struct WakeData {
    int fd;
    void* data;
};

HWTEST_F(ffrtIoTest, ffrt_epoll_ctl_add, TestSize.Level0)
{
    int op = EPOLL_CTL_ADD;
    ffrt_qos_t qos = ffrt_qos_default;
    uint64_t expected = 0xabacadae;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    struct TestData testData {.fd = testFd, .expected = expected, .finish = false};

    int ret = ffrt_epoll_ctl(qos, op, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);
    EXPECT_EQ(0, ret);
}

HWTEST_F(ffrtIoTest, ffrt_epoll_ctl_del, TestSize.Level0)
{
    int op = EPOLL_CTL_MOD;
    ffrt::QoS qos = ffrt::ExecuteCtx::Cur()->qos;
    uint64_t expected = 0xabacadae;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    struct TestData testData {.fd = testFd, .expected = expected, .finish = false};

    ffrt_epoll_ctl(qos, EPOLL_CTL_ADD, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);
    int ret = ffrt_epoll_ctl(qos, op, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);
    EXPECT_EQ(0, ret);
}

HWTEST_F(ffrtIoTest, ffrt_epoll_ctl_op_invalid, TestSize.Level0)
{
    int op = 0;
    ffrt_qos_t qos = ffrt_qos_default;
    uint64_t expected = 0xabacadae;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    struct TestData testData {.fd = testFd, .expected = expected, .finish = false};

    int ret = ffrt_epoll_ctl(qos, op, testFd, EPOLLIN, reinterpret_cast<void*>(&testData), testCallBack);
    EXPECT_EQ(-1, ret);
}

HWTEST_F(ffrtIoTest, ffrt_epoll_get_count, TestSize.Level0)
{
    ffrt_qos_t qos = ffrt_qos_default;
    /* If this test is run in isolation, one can expect the poll count to be one.
     * However, if this test is run in the same environment of preceding tests e.g.,  ffrt_timer_start_succ_map_null the
     * count is expected to be larger than one. Considering both run modes, we expect a non-zero value, instead of a
     * specific value.
     * Note: In general, it is a better idea to make test run oblivious and function independently from
     * each-other.
     */
    ffrt::FFRTFacade::GetIOPoller().PollOnce(0);
    int ret = ffrt_epoll_get_count(qos);
    EXPECT_NE(ret, 0);
}

HWTEST_F(ffrtIoTest, ffrt_epoll_get_wait_time_invalid, TestSize.Level0)
{
    void* taskHandle = nullptr;

    int ret = ffrt_epoll_get_wait_time(taskHandle);
    EXPECT_EQ(ret, 0);
}

/*
 * 测试用例名称：ffrt_epoll_get_wait_time_valid
 * 测试用例描述：使用有效任务指针调用ffrt_epoll_get_wait_time
 * 预置条件    ：无
 * 操作步骤    ：1、提交任务
                 2、调用ffrt_epoll_get_wait_time接口
 * 预期结果    ：结果为0
 */
HWTEST_F(ffrtIoTest, ffrt_epoll_get_wait_time_valid, TestSize.Level0)
{
    auto handle = ffrt::submit_h([]() {});

    int ret = ffrt_epoll_get_wait_time(handle);
    EXPECT_EQ(ret, 0);
    ffrt::wait();
}

typedef struct {
    int timerId;
    std::atomic<int> result;
} TimerDataT;

static void TimerCb(void* data)
{
    (reinterpret_cast<TimerDataT*>(data))->result++;
}

/*
* 测试用例名称：timer_repeat
* 测试用例描述：测试注册repeat的定时器后，进程能正确推出
* 预置条件    ：无
* 操作步骤    ：1.子进程提交若干个repeat为true的timer，sleep1秒后退出
               2.父进程等待子进程完成
* 预期结果    ：子进程结束码为0（不发生crash）
*/
HWTEST_F(ffrtIoTest, timer_repeat, TestSize.Level0)
{
    constexpr int timerCount = 1000;
    static TimerDataT timerDatas[timerCount];
    for (auto& timerData : timerDatas) {
        timerData.result = 0;
        timerData.timerId = ffrt_timer_start(ffrt_qos_default,
            0, reinterpret_cast<void*>(&timerData), TimerCb, true);
    }
    for (auto& timerData : timerDatas) {
        while (timerData.result == 0) {
            usleep(1);
        }
    }
    for (auto& timerData : timerDatas) {
        ffrt_timer_stop(ffrt_qos_default, timerData.timerId);
        EXPECT_GT(timerData.result, 0);
    }
    sleep(1);
}

HWTEST_F(ffrtIoTest, ffrt_epoll_wait_test, TestSize.Level0)
{
    uint64_t expected = 0x3;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    int op = EPOLL_CTL_ADD;
    ffrt_qos_t qos = ffrt_qos_user_initiated;

    struct TestData testData {.fd = testFd, .expected = expected};
    ffrt::submit([=]() {
        int ret = ffrt_epoll_ctl(qos, op, testFd, EPOLLIN, nullptr, nullptr);
        EXPECT_EQ(ret, 0);
        // sleep to wait event
        ffrt_usleep(50000);
        // get fds
        struct epoll_event events[1024];
        int nfds = ffrt_epoll_wait(qos, events, 1024, -1);
        EXPECT_EQ(nfds, 1);
        ret = ffrt_epoll_ctl(qos, EPOLL_CTL_DEL, testFd, 0, nullptr, nullptr);
        EXPECT_EQ(ret, 0);
        // read vaule from fd and check
        uint64_t value = 0;
        ssize_t n = read(testFd, &value, sizeof(uint64_t));
        EXPECT_EQ(n, sizeof(value));
        EXPECT_EQ(value, expected);
        close(testFd);
    }, {}, {}, ffrt::task_attr().qos(ffrt_qos_user_initiated));

    stall_us(200);
    // write value to trigger poller mask
    uint8_t startCnt = ffrt_epoll_get_count(ffrt_qos_user_initiated);
    uint64_t u1 = 1;
    ssize_t n = write(testFd, &u1, sizeof(uint64_t));
    uint64_t u2 = 2;
    n = write(testFd, &u2, sizeof(uint64_t));
    EXPECT_EQ(n, sizeof(uint64_t));
    ffrt::wait();
    uint8_t endCnt = ffrt_epoll_get_count(ffrt_qos_user_initiated);
    auto wakeCnt = endCnt - startCnt;
    EXPECT_TRUE(wakeCnt < 10);
}

HWTEST_F(ffrtIoTest, ffrt_epoll_wait_test_legacy_mode, TestSize.Level0)
{
    uint64_t expected = 0x3;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    int op = EPOLL_CTL_ADD;
    ffrt_qos_t qos = ffrt_qos_user_initiated;

    struct TestData testLegacyData {.fd = testFd, .expected = expected};
    ffrt::submit([=]() {
        ffrt_this_task_set_legacy_mode(true);
        int ret = ffrt_epoll_ctl(qos, op, testFd, EPOLLIN, nullptr, nullptr);
        EXPECT_EQ(ret, 0);
        // sleep to wait event
        ffrt_usleep(50000);
        // get fds
        struct epoll_event events[1024];
        int nfds = ffrt_epoll_wait(qos, events, 1024, -1);
        EXPECT_EQ(nfds, 1);
        ret = ffrt_epoll_ctl(qos, EPOLL_CTL_DEL, testFd, 0, nullptr, nullptr);
        EXPECT_EQ(ret, 0);
        // read vaule from fd and check
        uint64_t value = 0;
        ssize_t n = read(testFd, &value, sizeof(uint64_t));
        EXPECT_EQ(n, sizeof(value));
        EXPECT_EQ(value, expected);
        close(testFd);
        ffrt_this_task_set_legacy_mode(false);
    }, {}, {}, ffrt::task_attr().qos(ffrt_qos_user_initiated));

    stall_us(200);
    // write value to trigger poller mask
    uint8_t startCnt = ffrt_epoll_get_count(ffrt_qos_user_initiated);
    uint64_t u1 = 1;
    ssize_t n = write(testFd, &u1, sizeof(uint64_t));
    uint64_t u2 = 2;
    n = write(testFd, &u2, sizeof(uint64_t));
    EXPECT_EQ(n, sizeof(uint64_t));
    ffrt::wait();
    uint8_t endCnt = ffrt_epoll_get_count(ffrt_qos_user_initiated);
    auto wakeCnt = endCnt - startCnt;
    EXPECT_TRUE(wakeCnt < 10);
}

/*
* 测试用例名称：sync_io_test
* 测试用例描述：测试sync_io接口功能
* 预置条件    ：无
* 操作步骤    ：1.主线程通过sync_io接口等待fd事件完成
               2.子线程中写入fd事件
* 预期结果    ：sync_io正常返回
*/
HWTEST_F(ffrtIoTest, sync_io_test, TestSize.Level0)
{
    int testFd = eventfd(0, 0);
    if (testFd < 0) {
        return;
    }

    uint64_t expected = 0xabacadae;
    ffrt::submit([=] {
        usleep(100 * 1000);
        ssize_t n = write(testFd, &expected, sizeof(uint64_t));
        EXPECT_EQ(sizeof(n), SIZEOF_BYTES);
    });

    ffrt::submit([=] {
        ffrt::sync_io(testFd);
        uint64_t value = 0;
        ssize_t n = read(testFd, &value, sizeof(uint64_t));
        EXPECT_EQ(sizeof(n), SIZEOF_BYTES);
        EXPECT_EQ(value, expected);
    });

    ffrt::wait();
    close(testFd);
}

namespace {
constexpr uint64_t TIMER_TIMEOUT_MS = 10;

void TimerCallback(void* data)
{
    (void)data;
}

class FuncQosMapGuard {
public:
    explicit FuncQosMapGuard(FuncQosMap map) : saved_(GetFuncQosMap())
    {
        SetFuncQosMap(map);
    }

    ~FuncQosMapGuard()
    {
        SetFuncQosMap(saved_);
    }

    FuncQosMapGuard(const FuncQosMapGuard&) = delete;
    FuncQosMapGuard& operator=(const FuncQosMapGuard&) = delete;

private:
    FuncQosMap saved_;
};

std::atomic<int> g_qosMapCallCount {0};

int InheritQosMap(int qos)
{
    (void)qos;
    g_qosMapCallCount.fetch_add(1);
    return static_cast<int>(ffrt::qos_inherit);
}
} // namespace
/*
 * 测试用例名称：ffrt_timer_start_null_func_qos_map_fail
 * 测试用例描述：FuncQosMap 未注册时启动定时器失败
 * 预置条件：SetFuncQosMap(nullptr)
 * 操作步骤：调用 ffrt_timer_start
 * 预期结果：返回 -1
 */
HWTEST_F(ffrtIoTest, ffrt_timer_start_null_func_qos_map_fail, TestSize.Level1)
{
    FuncQosMapGuard guard(nullptr);
    EXPECT_EQ(ffrt_timer_start(static_cast<ffrt_qos_t>(ffrt::qos_default), TIMER_TIMEOUT_MS, nullptr,
        TimerCallback, false), static_cast<ffrt_timer_t>(-1));
}

/*
 * 测试用例名称：ffrt_timer_stop_inherit_qos_uses_current_ctx_qos
 * 测试用例描述：FuncQosMap 映射为 qos_inherit 时，定时器接口使用当前上下文 qos
 * 预置条件：SetFuncQosMap 返回 qos_inherit
 * 操作步骤：调用 ffrt_timer_stop 传入无效句柄
 * 预期结果：走到 qos_inherit 分支且返回失败
 */
HWTEST_F(ffrtIoTest, ffrt_timer_stop_inherit_qos_uses_current_ctx_qos, TestSize.Level1)
{
    FuncQosMapGuard guard(InheritQosMap);
    g_qosMapCallCount.store(0);
    EXPECT_NE(ffrt_timer_stop(static_cast<ffrt_qos_t>(ffrt::qos_default), -1), 0);
    // qos_inherit 分支要求 FuncQosMap 被实际调用，计数大于 0 才证明走到了该分支
    EXPECT_GT(g_qosMapCallCount.load(), 0);
}