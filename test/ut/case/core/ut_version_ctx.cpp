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
#include "dfx/log/ffrt_log_api.h"
#include "../../common.h"
#include "core/entity.h"
#include "core/version_ctx.h"
#include "tm/scpu_task.h"

using namespace std;
using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif
using namespace ffrt;

class VersionCtxTest : public testing::Test {
protected:
    void TearDown() override
    {
        ffrt::Entity::Instance()->versionTrashcan.clear();
    }
};

/*
 * 测试用例名称：ffrt_version_ctx_merge_child_idle_success
 * 测试用例描述：子版本处于 IDLE 时，父版本 produced 触发子版本合并
 * 预置条件    ：root 上 AddProducer 生成 IDLE 子版本，并挂一个消费者
 * 操作步骤    ：root.onProduced()
 * 预期结果    ：子版本的 producer 合并到父版本，父版本状态与子版本一致
 */
HWTEST_F(VersionCtxTest, ffrt_version_ctx_merge_child_idle_success, TestSize.Level1)
{
    int data = 0;
    VersionCtx root(&data, nullptr, nullptr);
    SCPUEUTask producer(nullptr, nullptr, 0);
    SCPUEUTask consumer(nullptr, nullptr, 0);
    root.AddProducer(&producer);
    ASSERT_NE(root.last, nullptr);
    EXPECT_EQ(root.last->status, DataStatus::IDLE);
    root.AddConsumer(&consumer, NestType::DEFAULT);
    root.onProduced();
    EXPECT_EQ(root.myProducer, &producer);
}

/*
 * 测试用例名称：ffrt_version_ctx_merge_child_ready_notify_success
 * 测试用例描述：子版本处于 READY 时，父版本 produced 触发合并并通知消费者
 * 预置条件    ：root 上 AddConsumer 生成 READY 子版本
 * 操作步骤    ：root.onProduced()
 * 预期结果    ：父版本状态为 READY
 */
HWTEST_F(VersionCtxTest, ffrt_version_ctx_merge_child_ready_notify_success, TestSize.Level1)
{
    int data = 0;
    VersionCtx root(&data, nullptr, nullptr);
    SCPUEUTask consumer(nullptr, nullptr, 0);
    root.AddConsumer(&consumer, NestType::DEFAULT);
    ASSERT_NE(root.last, nullptr);
    EXPECT_EQ(root.last->status, DataStatus::READY);
    root.onProduced();
    EXPECT_EQ(root.status, DataStatus::READY);
}

/*
 * 测试用例名称：ffrt_version_ctx_on_consumed_unknown_consumer_noop
 * 测试用例描述：未知消费者调用 onConsumed 不影响已有消费关系
 * 预置条件    ：子版本上挂一个消费者
 * 操作步骤    ：用未注册的消费者调用 onConsumed
 * 预期结果    ：已有消费者保持不变，状态不变
 */
HWTEST_F(VersionCtxTest, ffrt_version_ctx_on_consumed_unknown_consumer_noop, TestSize.Level1)
{
    int data = 0;
    VersionCtx root(&data, nullptr, nullptr);
    SCPUEUTask known(nullptr, nullptr, 0);
    SCPUEUTask unknown(nullptr, nullptr, 0);
    root.AddConsumer(&known, NestType::DEFAULT);
    ASSERT_NE(root.last, nullptr);
    VersionCtx* child = root.last;
    child->onConsumed(&unknown);
    EXPECT_EQ(child->consumers.count(&known), 1U);
}