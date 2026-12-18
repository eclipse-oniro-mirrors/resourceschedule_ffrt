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

#include <algorithm>
#include <mutex>
#include <set>
#include <thread>
#include <vector>
#include <gtest/gtest.h>
#include "ffrt_inner.h"
#include "dfx/log/ffrt_log_api.h"
#include "../../common.h"
#include "tm/task_factory.h"
#include "tm/uv_task.h"

using namespace std;
using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif
using namespace ffrt;

class TaskFactoryTest : public testing::Test {
};

namespace ffrt {
template <typename T>
TaskFactory<T>& TaskFactory<T>::Instance()
{
    static TaskFactory<T> fac;
    return fac;
}
}

namespace TmTest {
class MyTask : public ffrt::TaskBase {
public:
    MyTask() : ffrt::TaskBase(ffrt_invalid_task, nullptr) {}
private:
    void FreeMem() override { ffrt::TaskFactory<MyTask>::Free(this); }
    void Prepare() override {}
    void Ready() override {}
    void Cancel() override {}
    void Finish() override {}
    void Execute() override {}
    ffrt::BlockType Block() override { return ffrt::BlockType::BLOCK_THREAD; }
    void Wake() override {}
    void SetQos(const QoS& newQos) override {}
    std::string GetLabel() const override { return "my-task"; }
    ffrt::BlockType GetBlockType() const override { return ffrt::BlockType::BLOCK_THREAD; }
};

void TestTaskFactory(bool isSimpleAllocator)
{
    MyTask* task = ffrt::TaskFactory<MyTask>::Alloc();
    uint32_t taskCount = ffrt::TaskFactory<MyTask>::GetUnfreedMem().size();
    EXPECT_EQ(taskCount, ffrt::TaskFactory<MyTask>::GetUnfreedMemSize());
#ifdef FFRT_BBOX_ENABLE
    EXPECT_FALSE(ffrt::TaskFactory<MyTask>::HasBeenFreed(task));
#else
    EXPECT_TRUE(isSimpleAllocator || !ffrt::TaskFactory<MyTask>::HasBeenFreed(task));
#endif

    std::vector<ffrt::TaskBase*> tasks;
    new(task) MyTask();
    tasks.push_back(task);
    for (auto task : tasks) {
        task->DecDeleteRef();
    }

    uint32_t newCount = ffrt::TaskFactory<MyTask>::GetUnfreedMem().size();
    EXPECT_EQ(newCount, ffrt::TaskFactory<MyTask>::GetUnfreedMemSize());
#ifdef FFRT_BBOX_ENABLE
    EXPECT_GT(taskCount, newCount);
#else
    if (!isSimpleAllocator) {
        EXPECT_GT(taskCount, ffrt::TaskFactory<MyTask>::GetUnfreedMem().size());
    }
#endif
    EXPECT_TRUE(ffrt::TaskFactory<MyTask>::HasBeenFreed(task));
}

template <typename T>
class CustomTaskManager {
public:
    T* Alloc()
    {
        mutex.lock();
        T* res = reinterpret_cast<T*>(malloc(sizeof(T)));
        allocedTask.insert(res);
        mutex.unlock();
        return res;
    }

    void Free(T* task)
    {
        mutex.lock();
        allocedTask.erase(task);
        free(task);
        mutex.unlock();
    }

    void LockMem()
    {
        mutex.lock();
    }

    void UnlockMem()
    {
        mutex.unlock();
    }

    bool HasBeenFreed(T* task)
    {
        return allocedTask.find(task) == allocedTask.end();
    }

    std::vector<void*> GetUnfreedMem()
    {
        std::vector<void*> res;
        res.reserve(allocedTask.size());
        std::transform(allocedTask.begin(), allocedTask.end(), std::inserter(res, res.end()), [](T* ptr) {
            return static_cast<void*>(ptr);
        });
        return res;
    }

    std::size_t GetUnfreedMemSize()
    {
        return allocedTask.size();
    }

private:
    std::mutex mutex;
    std::set<T*> allocedTask;
};
static CustomTaskManager<MyTask>* g_customTaskManager = nullptr;

MyTask* CustomAlloc()
{
    return g_customTaskManager == nullptr ? nullptr : g_customTaskManager->Alloc();
}

void CustomFree(MyTask* task)
{
    if (g_customTaskManager != nullptr) {
        g_customTaskManager->Free(task);
    }
}

std::vector<void*> CustomGetUnfreedMem()
{
    return g_customTaskManager == nullptr ? std::vector<void*>() : g_customTaskManager->GetUnfreedMem();
}

std::size_t CustomGetUnfreedMemSize()
{
    return g_customTaskManager == nullptr ? 0 : g_customTaskManager->GetUnfreedMemSize();
}

bool CustomHasBeenFreed(MyTask* task)
{
    return g_customTaskManager == nullptr || g_customTaskManager->HasBeenFreed(task);
}

void CustomLockMem()
{
    if (g_customTaskManager != nullptr) {
        g_customTaskManager->LockMem();
    }
}

void CustomUnlockMem()
{
    if (g_customTaskManager != nullptr) {
        g_customTaskManager->UnlockMem();
    }
}
} // namespace TmTest

/*
 * 测试用例名称：ffrt_task_factory_simple_allocator_success
* 测试用例描述：测试使用SimpleAllocator时，任务能够成功申请释放
* 预置条件    ：注册使用SimpleAllocator的内存分配函数
* 操作步骤    ：使用TaskFactory申请一个自定义Task的实例，初始化后调用各自的DecDeleteRef释放
* 预期结果    ：能够正常申请和释放，释放前后GetUnFreedMem读取数组的值小于释放前
*/
HWTEST_F(TaskFactoryTest, ffrt_task_factory_simple_allocator_success, TestSize.Level0)
{
    ffrt::TaskFactory<TmTest::MyTask>::RegistCb(
        ffrt::SimpleAllocator<TmTest::MyTask>::AllocMem,
        ffrt::SimpleAllocator<TmTest::MyTask>::FreeMem,
        ffrt::SimpleAllocator<TmTest::MyTask>::FreeMem_,
        ffrt::SimpleAllocator<TmTest::MyTask>::getUnfreedMem,
        ffrt::SimpleAllocator<TmTest::MyTask>::getUnfreedMemSize,
        ffrt::SimpleAllocator<TmTest::MyTask>::HasBeenFreed,
        ffrt::SimpleAllocator<TmTest::MyTask>::LockMem,
        ffrt::SimpleAllocator<TmTest::MyTask>::UnlockMem);

    TmTest::TestTaskFactory(true);
}

/*
 * 测试用例名称：ffrt_task_factory_custom_manager_success
* 测试用例描述：测试使用自定义管理器时，任务能够成功申请释放
* 预置条件    ：注册自定义Task内存分配函数
* 操作步骤    ：使用TaskFactory申请一个自定义Task的实例，初始化后调用各自的DecDeleteRef释放
* 预期结果    ：能够正常申请和释放，释放前后GetUnFreedMem读取数组的值小于释放前
*/
HWTEST_F(TaskFactoryTest, ffrt_task_factory_custom_manager_success, TestSize.Level0)
{
    TmTest::CustomTaskManager<TmTest::MyTask> custom_manager;
    TmTest::g_customTaskManager = &custom_manager;
    ffrt::TaskFactory<TmTest::MyTask>::RegistCb(
        TmTest::CustomAlloc,
        TmTest::CustomFree,
        TmTest::CustomFree,
        TmTest::CustomGetUnfreedMem,
        TmTest::CustomGetUnfreedMemSize,
        TmTest::CustomHasBeenFreed,
        TmTest::CustomLockMem,
        TmTest::CustomUnlockMem);

    TmTest::TestTaskFactory(false);
    TmTest::g_customTaskManager = nullptr;
}

/*
 * 测试用例名称：ffrt_task_factory_uv_task_free_success
* 测试用例描述：测试使用SimpleAllocator时，UVTask的TaskFactory接口正常
* 预置条件    ：无
* 操作步骤    ：1、向TaskFactory申请一个UVTask实例
               2、调用TaskFactory的HasBeenFreed、Free_接口
* 预期结果    ：任务是否释放符合预期
*/
HWTEST_F(TaskFactoryTest, ffrt_task_factory_uv_task_free_success, TestSize.Level1)
{
    ffrt::UVTask* task = ffrt::TaskFactory<ffrt::UVTask>::Alloc();
    EXPECT_EQ(ffrt::TaskFactory<ffrt::UVTask>::HasBeenFreed(task), false);
    ffrt::TaskFactory<ffrt::UVTask>::Free_(task);
    EXPECT_EQ(ffrt::TaskFactory<ffrt::UVTask>::HasBeenFreed(task), true);
}

/*
 * 测试用例名称：ffrt_task_factory_delete_ref_concurrent_success
* 测试用例描述：测试使用自定义管理器时，在并发情况下增减引用计数接口正常
* 预置条件    ：注册自定义Task内存分配函数
* 操作步骤    ：创建2批线程，分别使用自定义管理器创建任务并减少引用计数和获取尝试增加引用计数成功的任务并减少引用计数
* 预期结果    ：任务引用计数符合预期
*/
HWTEST_F(TaskFactoryTest, ffrt_task_factory_delete_ref_concurrent_success, TestSize.Level0)
{
    ffrt::TaskFactory<TmTest::MyTask>::RegistCb(
        ffrt::SimpleAllocator<TmTest::MyTask>::AllocMem,
        ffrt::SimpleAllocator<TmTest::MyTask>::FreeMem,
        ffrt::SimpleAllocator<TmTest::MyTask>::FreeMem_,
        ffrt::SimpleAllocator<TmTest::MyTask>::getUnfreedMem,
        ffrt::SimpleAllocator<TmTest::MyTask>::getUnfreedMemSize,
        ffrt::SimpleAllocator<TmTest::MyTask>::HasBeenFreed,
        ffrt::SimpleAllocator<TmTest::MyTask>::LockMem,
        ffrt::SimpleAllocator<TmTest::MyTask>::UnlockMem);

    int threadCnt = 100;
    std::thread decDeleteRefThreads[threadCnt];
    std::thread incDeleteRefThreads[threadCnt];
    for (int threadIndex = 0; threadIndex < threadCnt; threadIndex++) {
        decDeleteRefThreads[threadIndex] = std::thread([&] {
            std::vector<TmTest::MyTask*> tasks;
            int taskCount = 1000;
            for (int i = 0; i < taskCount; i++) {
                TmTest::MyTask* task = ffrt::TaskFactory<TmTest::MyTask>::Alloc();
                new(task) TmTest::MyTask();
                tasks.push_back(task);
            }
            for (auto& task : tasks) {
                EXPECT_TRUE(task->DecDeleteRef() > 0);
            }
        });

        incDeleteRefThreads[threadIndex] = std::thread([&] {
            std::vector<void*> unfreeVec = TaskFactory<TmTest::MyTask>::GetUnfreedTasksFiltered();
            for (auto& unfree : unfreeVec) {
                auto t = reinterpret_cast<TmTest::MyTask*>(unfree);
                EXPECT_TRUE(t->DecDeleteRef() > 0);
            }
        });
    }

    for (auto& t : decDeleteRefThreads) {
        t.join();
    }
    for (auto& t : incDeleteRefThreads) {
        t.join();
    }
}