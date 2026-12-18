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
#include <string>
#include "eu/osattr_manager.h"
#include "ffrt_inner.h"
#include "util/ffrt_facade.h"
#include "../../common.h"

using namespace testing;
#ifdef HWTEST_TESTING_EXT_ENABLE
using namespace testing::ext;
#endif
using namespace ffrt;

class CgroupQosTest : public testing::Test {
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
 * 测试用例名称：ffrt_set_cgroup_attr_func_qos_map_null_fail
 * 测试用例描述：测试ffrt_set_cgroup_attr接口在funcQosMap为nullptr时的返回值
 * 预置条件：无
 * 操作步骤：1、调用SetFuncQosMap接口，设置funcQosMap为nullptr
            2、调用ffrt_set_cgroup_attr接口，传入正常attr
            3、恢复原始的funcQosMap
 * 预期结果：返回-1
 */
HWTEST_F(CgroupQosTest, ffrt_set_cgroup_attr_func_qos_map_null_fail, TestSize.Level1)
{
    FuncQosMap pre = ffrt::GetFuncQosMap();
    ffrt::SetFuncQosMap(nullptr);
    ffrt_os_sched_attr attr {};
    int ret = ffrt_set_cgroup_attr(static_cast<ffrt_qos_t>(1), &attr);
    EXPECT_EQ(ret, -1);
    ffrt::SetFuncQosMap(pre);
}

/*
 * 测试用例名称：ffrt_this_task_update_qos_outside_task_fail
 * 测试用例描述：非 ffrt 任务线程调用 update_qos 失败
 * 预期结果    ：返回非 0
 */
HWTEST_F(CgroupQosTest, ffrt_this_task_update_qos_outside_task_fail, TestSize.Level1)
{
    EXPECT_NE(ffrt::this_task::update_qos(ffrt::qos_default), 0);
}