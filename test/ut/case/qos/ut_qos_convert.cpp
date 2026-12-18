/*
 * Copyright (c) 2024 Huawei Device Co., Ltd.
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
#include <fcntl.h>
#include "eu/qos_interface.h"
#include "cpp/qos_convert.h"
#include "eu/osattr_manager.h"
#include "sync/delayed_worker.h"
#include "util/ffrt_facade.h"
#include "../../common.h"

using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif
using namespace ffrt;

class QosConvertTestCase : public testing::Test {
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
 * 测试用例名称：GetDynamicQosTest
 * 测试用例描述：验证未注册 qos 映射时动态 qos 转换失败
 * 预置条件：FuncQosMap 未注册
 * 操作步骤：调用 GetDynamicQos
 * 预期结果：返回 -1
 */
HWTEST_F(QosConvertTestCase, GetDynamicQosTest, TestSize.Level1)
{
    qos tmpQos = qos_default;
    int ret = GetDynamicQos(tmpQos);
    EXPECT_EQ(ret, -1);
}

/*
 * 测试用例名称：GetStaticQosTest
 * 测试用例描述：验证未注册 qos 映射时静态 qos 转换失败
 * 预置条件：FuncQosMap 未注册
 * 操作步骤：调用 GetStaticQos
 * 预期结果：返回 -1
 */
HWTEST_F(QosConvertTestCase, GetStaticQosTest, TestSize.Level1)
{
    qos tmpQos = qos_default;
    int ret = GetStaticQos(tmpQos);
    EXPECT_EQ(ret, -1);
}

/*
 * 测试用例名称：IsDelayerWorkerThreadTest
 * 测试用例描述：验证延时 worker 线程判定接口
 * 预置条件：无
 * 操作步骤：在非延时 worker 线程上调用判定接口
 * 预期结果：返回 false
 */
HWTEST_F(QosConvertTestCase, IsDelayerWorkerThreadTest, TestSize.Level0)
{
    DelayedWorker::ThreadEnvCreate();
    sleep(1);
    bool ret = DelayedWorker::IsDelayerWorkerThread();
    EXPECT_EQ(ret, false);
}
