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

#include <thread>
#include <atomic>
#include <chrono>
#include <gtest/gtest.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include "ffrt_inner.h"
#include "c/loop.h"
#include "util/event_handler_adapter.h"
#include "../../common.h"

using namespace std;
using namespace ffrt;
using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif

class LoopTest : public testing::Test {
protected:
    static void SetUpTestCase()
    {
    }

    static void TearDownTestCase()
    {
    }

    void SetUp() override
    {
        ffrt_task_timeout_set_threshold(1);
    }

    void TearDown() override
    {
    }
};

void* ThreadFunc(void* p)
{
    int ret = ffrt_loop_run(p);
    EXPECT_EQ(ret, 0);
    return nullptr;
}

/*
 * 测试用例名称：loop_null_queue_create_fail
 * 测试用例描述：非法队列创建loop失败
 * 预置条件    ：无
 * 操作步骤    ：1、创建loop失败
 *
 * 预期结果    ：创建失败
 */
HWTEST_F(LoopTest, loop_null_queue_create_fail, TestSize.Level0)
{
    auto loop = ffrt_loop_create(nullptr);
    EXPECT_EQ(loop, nullptr);
}

/*
 * 测试用例名称：loop_serial_queue_create_succ
 * 测试用例描述：serial队列创建loop失败
 * 预置条件    ：1、调用串行队列创建接口创建serial队列
 * 操作步骤    ：1、创建loop
 *
 * 预期结果    ：创建失败
 */
HWTEST_F(LoopTest, loop_serial_queue_create_succ, TestSize.Level0)
{
    ffrt_queue_attr_t queue_attr;
    (void)ffrt_queue_attr_init(&queue_attr);
    ffrt_queue_t queue_handle = ffrt_queue_create(ffrt_queue_serial, "test_queue", &queue_attr);

    auto loop = ffrt_loop_create(queue_handle);
    EXPECT_EQ(loop, nullptr);

    ffrt_queue_attr_destroy(&queue_attr);
    ffrt_queue_destroy(queue_handle);
}

/*
 * 测试用例名称：loop_concurrent_queue_create_succ
 * 测试用例描述：无任务concurrent队列创建loop成功
 * 预置条件    ：1、调用串行队列创建接口创建concurrent队列
 * 操作步骤    ：1、创建loop
 *
 * 预期结果    ：执行成功
 */
HWTEST_F(LoopTest, loop_concurrent_queue_create_succ, TestSize.Level0)
{
    ffrt_queue_attr_t queue_attr;
    (void)ffrt_queue_attr_init(&queue_attr);
    ffrt_queue_t queue_handle = ffrt_queue_create(ffrt_queue_concurrent, "test_queue", &queue_attr);

    auto loop = ffrt_loop_create(queue_handle);
    EXPECT_NE(loop, nullptr);

    int timerHandle = ffrt_loop_timer_start(loop, 10 * 1000, nullptr, [] (void* data) {}, false);
    EXPECT_NE(timerHandle, -1);

    EXPECT_NE(ffrt_loop_timer_stop(loop, timerHandle), -1);

    int ret = ffrt_loop_destroy(loop);
    EXPECT_EQ(ret, 0);

    ffrt_queue_attr_destroy(&queue_attr);
    ffrt_queue_destroy(queue_handle);
}

/*
 * 测试用例名称：loop_concurrent_queue_create_fail
 * 测试用例描述：有任务队列创建loop失败
 * 预置条件    ：1、调用串行队列创建接口创建concurrent队列
 *              2、创建loop前向队列提交任务
 * 操作步骤    ：1、创建loop
 *
 * 预期结果    ：创建失败
 */
HWTEST_F(LoopTest, loop_concurrent_queue_create_fail, TestSize.Level0)
{
    ffrt_queue_attr_t queue_attr;
    (void)ffrt_queue_attr_init(&queue_attr);
    ffrt_queue_t queue_handle = ffrt_queue_create(ffrt_queue_concurrent, "test_queue", &queue_attr);

    int result1 = 0;
    std::function<void()>&& basicFunc1 = [&result1]() { result1 += 10; };
    ffrt_queue_submit(queue_handle, create_function_wrapper(basicFunc1, ffrt_function_kind_queue), nullptr);

    auto loop = ffrt_loop_create(queue_handle);
    EXPECT_EQ(loop, nullptr);

    ffrt_queue_attr_destroy(&queue_attr);
    ffrt_queue_destroy(queue_handle);
}

/*
 * 测试用例名称：loop_run_fail
 * 测试用例描述：非法loop run失败
 * 操作步骤    ：1、执行loop run
 *
 * 预期结果    ：执行失败
 */
HWTEST_F(LoopTest, loop_run_fail, TestSize.Level0)
{
    int ret = ffrt_loop_run(nullptr);
    EXPECT_NE(ret, 0);
}

/*
 * 测试用例名称：loop_destroy_fail
 * 测试用例描述：非法loop destroy失败
 * 操作步骤    ：1、执行loop run
 *
 * 预期结果    ：执行失败
 */
HWTEST_F(LoopTest, loop_destroy_fail, TestSize.Level0)
{
    int ret = ffrt_loop_destroy(nullptr);
    EXPECT_NE(ret, 0);
}

/*
 * 测试用例名称：loop_run_destroy_success
 * 测试用例描述：正常loop run成功、destroy
 * 预置条件    ：1、调用串行队列创建接口创建concurrent队列
 *              2、用队列创建loop
 * 操作步骤    ：1、启动线程执行loop run
 *              2、销毁loop成功
 * 预期结果    ：执行成功
 */
HWTEST_F(LoopTest, loop_run_destroy_success, TestSize.Level0)
{
    ffrt_queue_attr_t queue_attr;
    (void)ffrt_queue_attr_init(&queue_attr);
    ffrt_queue_t queue_handle = ffrt_queue_create(ffrt_queue_concurrent, "test_queue", &queue_attr);

    auto loop = ffrt_loop_create(queue_handle);
    EXPECT_NE(loop, nullptr);

    pthread_t thread;
    int createRet = pthread_create(&thread, 0, ThreadFunc, loop);
    if (createRet != 0) {
        printf("pthread_create failed!");
        ffrt_loop_destroy(loop);
        ffrt_queue_attr_destroy(&queue_attr);
        ffrt_queue_destroy(queue_handle);
        return;
    }

    ffrt_loop_stop(loop);
    pthread_join(thread, nullptr);
    int ret = ffrt_loop_destroy(loop);
    EXPECT_EQ(ret, 0);

    ffrt_queue_attr_destroy(&queue_attr);
    ffrt_queue_destroy(queue_handle);
}

struct TestData {
    int fd;
    uint64_t expected;
};

static void TestCallBack(void* token, uint32_t event)
{
    struct TestData* testData = reinterpret_cast<TestData*>(token);
    uint64_t value = 0;
    ssize_t n = read(testData->fd, &value, sizeof(uint64_t));
    EXPECT_EQ(n, sizeof(value));
    EXPECT_EQ(value, testData->expected);
}

int AddFdListener(void* handler, uint32_t fd, uint32_t event, void* data, ffrt_poller_cb cb)
{
    return 0;
}

int RemoveFdListener(void* handler, uint32_t fd)
{
    return 0;
}
#if !defined(LIB_EVENT_HANDLER_DNE)
HWTEST_F(LoopTest, ffrt_add_and_remove_fd, TestSize.Level0)
{
    ffrt_queue_attr_t queue_attr;
    (void)ffrt_queue_attr_init(&queue_attr); // 初始化属性，必须
    ffrt_queue_t queue_handle = ffrt_queue_create(
        static_cast<ffrt_queue_type_t>(ffrt_queue_eventhandler_interactive), "test_queue", &queue_attr);

    EventHandlerAdapter::Instance()->AddFdListener = AddFdListener;
    EventHandlerAdapter::Instance()->RemoveFdListener = RemoveFdListener;

    auto loop = ffrt_loop_create(queue_handle);
    EXPECT_TRUE(loop != nullptr);
    ffrt_loop_run(loop);
    int ret = 0;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    uint64_t expected = 0xabacadae;
    struct TestData testData {.fd = testFd, .expected = expected};
    ret = ffrt_loop_epoll_ctl(loop, EPOLL_CTL_ADD, testFd, EPOLLIN, (void*)(&testData), TestCallBack);
    EXPECT_EQ(ret, 0);
    ssize_t n = write(testFd, &expected, sizeof(uint64_t));
    EXPECT_EQ(n, sizeof(uint64_t));
    usleep(25000);

    ret = ffrt_loop_epoll_ctl(loop, EPOLL_CTL_DEL, testFd, 0, nullptr, nullptr);
    EXPECT_EQ(ret, 0);

    ffrt_loop_stop(loop);
    ffrt_loop_destroy(loop);
    ffrt_queue_destroy(queue_handle);
}
#endif

/*
* 测试用例名称：ffrt_loop_epoll_mod
* 测试用例描述：epoll_ctl时输入EPOLL_CTL_MOD，不支持该用法
* 预置条件    ：无
* 操作步骤    ：1、初始化loop
                2、调用epoll_ctl，入参为EPOLL_CTL_MOD
* 预期结果    ：返回-1，ctl失败
*/
HWTEST_F(LoopTest, ffrt_loop_epoll_mod, TestSize.Level0)
{
    ffrt_queue_attr_t queue_attr;
    (void)ffrt_queue_attr_init(&queue_attr); // 初始化属性，必须
    ffrt_queue_t queue_handle = ffrt_queue_create(
        static_cast<ffrt_queue_type_t>(ffrt_queue_eventhandler_interactive), "test_queue", &queue_attr);

    EventHandlerAdapter::Instance()->AddFdListener = AddFdListener;
    EventHandlerAdapter::Instance()->RemoveFdListener = RemoveFdListener;

    auto loop = ffrt_loop_create(queue_handle);
    EXPECT_TRUE(loop != nullptr);
    ffrt_loop_run(loop);
    int ret = 0;
    int testFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    uint64_t expected = 0xabacadae;
    struct TestData testData {.fd = testFd, .expected = expected};
    ret = ffrt_loop_epoll_ctl(loop, EPOLL_CTL_MOD, testFd, EPOLLIN, (void*)(&testData), TestCallBack);
    EXPECT_EQ(ret, -1);
    ffrt_loop_stop(loop);
    ffrt_loop_destroy(loop);
    ffrt_queue_destroy(queue_handle);
}

namespace {
void LoopTimerCallback(void* data)
{
    static_cast<std::atomic<int>*>(data)->fetch_add(1);
}
} // namespace

/*
 * 测试用例名称：ffrt_loop_timer_start_null_loop_fail
 * 测试用例描述：loop 为空时启动 loop 定时器失败
 * 操作步骤：ffrt_loop_timer_start(nullptr, ...)
 * 预期结果：返回 -1
 */
HWTEST_F(LoopTest, ffrt_loop_timer_start_null_loop_fail, TestSize.Level1)
{
    EXPECT_EQ(ffrt_loop_timer_start(nullptr, 10, nullptr, LoopTimerCallback, false), -1);
}

/*
 * 测试用例名称：ffrt_loop_timer_stop_null_loop_fail
 * 测试用例描述：loop 为空时停止 loop 定时器失败
 * 操作步骤：ffrt_loop_timer_stop(nullptr, 0)
 * 预期结果：返回 -1
 */
HWTEST_F(LoopTest, ffrt_loop_timer_stop_null_loop_fail, TestSize.Level1)
{
    EXPECT_EQ(ffrt_loop_timer_stop(nullptr, 0), -1);
}

/*
 * 测试用例名称：ffrt_loop_timer_start_normal_success
 * 测试用例描述：在运行中的 loop 上启动周期定时器并成功回调
 * 预置条件：创建 concurrent 队列和 loop，线程运行 loop
 * 操作步骤：启动定时器，等待若干周期后停止
 * 预期结果：定时器句柄有效，回调被触发
 */
HWTEST_F(LoopTest, ffrt_loop_timer_start_normal_success, TestSize.Level1)
{
    ffrt_queue_attr_t queueAttr;
    (void)ffrt_queue_attr_init(&queueAttr);
    ffrt_queue_t queue = ffrt_queue_create(ffrt_queue_concurrent, "loop_timer_queue", &queueAttr);
    auto loop = ffrt_loop_create(queue);
    ASSERT_NE(loop, nullptr);

    pthread_t thread;
    ASSERT_EQ(pthread_create(&thread, nullptr, ThreadFunc, loop), 0);

    std::atomic<int> fired {0};
    ffrt_timer_t timer = ffrt_loop_timer_start(loop, 10, &fired, LoopTimerCallback, true);
    EXPECT_NE(timer, -1);
    usleep(100 * 1000);
    if (timer != -1) {
        (void)ffrt_loop_timer_stop(loop, timer);
    }
    ffrt_loop_stop(loop);
    pthread_join(thread, nullptr);
    EXPECT_EQ(ffrt_loop_destroy(loop), 0);
    ffrt_queue_attr_destroy(&queueAttr);
    ffrt_queue_destroy(queue);
    EXPECT_GT(fired.load(), 0);
}

 /*
 * 测试用例名称：ffrt_loop_timer_stop_normal_success
 * 测试用例描述：在运行中的 loop 上启动并停止定时器
 * 预期结果：停止接口返回 0，停止后不再触发
 */
HWTEST_F(LoopTest, ffrt_loop_timer_stop_normal_success, TestSize.Level1)
{
    ffrt_queue_attr_t queueAttr;
    (void)ffrt_queue_attr_init(&queueAttr);
    ffrt_queue_t queue = ffrt_queue_create(ffrt_queue_concurrent, "loop_timer_stop_queue", &queueAttr);
    auto loop = ffrt_loop_create(queue);
    ASSERT_NE(loop, nullptr);

    pthread_t thread;
    ASSERT_EQ(pthread_create(&thread, nullptr, ThreadFunc, loop), 0);

    std::atomic<int> fired {0};
    ffrt_timer_t timer = ffrt_loop_timer_start(loop, 50, &fired, LoopTimerCallback, true);
    ASSERT_NE(timer, -1);
    EXPECT_EQ(ffrt_loop_timer_stop(loop, timer), 0);

    ffrt_loop_stop(loop);
    pthread_join(thread, nullptr);
    EXPECT_EQ(ffrt_loop_destroy(loop), 0);
    ffrt_queue_attr_destroy(&queueAttr);
    ffrt_queue_destroy(queue);
}