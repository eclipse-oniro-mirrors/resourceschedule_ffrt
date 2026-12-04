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

#include "dfx/dfx_watchpoint.h"
#include "dfx/trace/ffrt_trace_chain.h"
#include "dfx/watchdog/watchdog_util.h"
#include "dfx/async_stack/ffrt_async_stack.h"
#include "dfx/trace_record/ffrt_trace_record.h"
#include "dfx/sysevent/sysevent.h"
#include "tm/cpu_task.h"
#include "tm/queue_task.h"
#include "tm/uv_task.h"
#include "tm/task_base.h"
#include "eu/co_routine.h"
#include "eu/cpu_worker.h"
#include "core/task_attr_private.h"
#include "util/time_format.h"
#include "util/ffrt_facade.h"

namespace ffrt {

std::atomic<uint32_t> DfxWatchPoint::m_globalFlags { 0 };

FFRT_NOINLINE
void DfxWatchPoint::OnNormalTaskSubmitExtd(CPUEUTask* task, const task_attr_private* attr)
{
#ifdef FFRT_ENABLE_HITRACE_CHAIN
    if (FFRTFacade::GetTraceChainAdapter().HiTraceChainGetId().valid == HITRACE_ID_VALID) {
        task->traceId_ = FFRTFacade::GetTraceChainAdapter().HiTraceChainCreateSpan();
    }
#endif
#ifdef FFRT_ASYNC_STACKTRACE
    task->stackId = FFRTCollectAsyncStack(ASYNC_TYPE_FFRT_POOL);
#endif
    if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
        FFRT_SUBMIT_MARKER(task->gid);
    }
    FFRTTraceRecord::TaskSubmit<ffrt_normal_task>(task->qos_, &task->createTime);
#ifdef FFRT_OH_WATCHDOG_ENABLE
    if (attr != nullptr && attr->timeout_ != 0) {
        task->isWatchdogEnable = true;
        AddTaskToWatchdog(task->gid);
        SendTimeoutWatchdog(task->gid, attr->timeout_, attr->delay_, attr->timeoutCb_);
    }
#endif
}

FFRT_NOINLINE
void DfxWatchPoint::OnNormalTaskSubmitFailedExtd(CPUEUTask* task)
{
#ifdef FFRT_OH_WATCHDOG_ENABLE
    // roll back watchdog
    if (task->isWatchdogEnable) {
        RemoveTaskFromWatchdog(task->gid);
    }
#endif
}

FFRT_NOINLINE
void DfxWatchPoint::BeforeNormalTaskExecuteThreadModeExtd(CPUEUTask* task)
{
#ifdef FFRT_ASYNC_STACKTRACE
    FFRTSetStackId(task->stackId);
#endif
    FFRTTraceRecord::TaskExecute(&task->executeTime);
#ifdef FFRT_OH_WATCHDOG_ENABLE
    if (task->isWatchdogEnable) {
        RemoveTaskFromWatchdog(task->gid);
    }
#endif
}

FFRT_NOINLINE
void DfxWatchPoint::BeforeNormalTaskExecuteCoroutineModeExtd(CPUEUTask* task)
{
    FFRTTraceRecord::TaskExecute(&task->executeTime);
#ifdef FFRT_OH_WATCHDOG_ENABLE
    if (task->isWatchdogEnable) {
        RemoveTaskFromWatchdog(task->gid);
    }
#endif
}

FFRT_NOINLINE
void DfxWatchPoint::AfterNormalTaskFinishExtd(CPUEUTask* task)
{
    FFRTTraceRecord::TaskDone<ffrt_normal_task>(task->qos_);
    FFRTTraceRecord::TaskDone<ffrt_normal_task>(task->qos_, task);
}

FFRT_NOINLINE
void DfxWatchPoint::OnNormalTaskMemFreeExtd(CPUEUTask* task)
{
#ifdef FFRT_ASYNC_STACKTRACE
    FFRTReleaseStackId(task->stackId);
#endif
}

FFRT_NOINLINE
void DfxWatchPoint::OnQueueTaskSubmitExtd(QueueTask* task)
{
#ifdef FFRT_ENABLE_HITRACE_CHAIN
    if (FFRTFacade::GetTraceChainAdapter().HiTraceChainGetId().valid == HITRACE_ID_VALID) {
        task->traceId_ = FFRTFacade::GetTraceChainAdapter().HiTraceChainCreateSpan();
    }
#endif
#ifdef FFRT_ASYNC_STACKTRACE
    task->stackId = FFRTCollectAsyncStack(ASYNC_TYPE_FFRT_QUEUE);
#endif
    FFRTTraceRecord::TaskSubmit<ffrt_queue_task>(task->qos_, &task->createTime);
}

FFRT_NOINLINE
void DfxWatchPoint::BeforeQueueTaskExecuteExtd(QueueTask* task)
{
#ifdef FFRT_ENABLE_HITRACE_CHAIN
    if (task->traceId_.valid == HITRACE_ID_VALID) {
        FFRTFacade::GetTraceChainAdapter().HiTraceChainRestoreId(&task->traceId_);
    }
#endif
#ifdef FFRT_ASYNC_STACKTRACE
    FFRTSetStackId(task->stackId);
#endif
    FFRTTraceRecord::TaskExecute(&task->executeTime);
}

FFRT_NOINLINE
void DfxWatchPoint::AfterQueueTaskExecuteExtd(QueueTask* task)
{
#ifdef FFRT_ENABLE_HITRACE_CHAIN
    if (task->traceId_.valid == HITRACE_ID_VALID) {
        FFRTFacade::GetTraceChainAdapter().HiTraceChainClearId();
    }
#endif
    if (task->createTime != 0) {
        FFRTTraceRecord::TaskDone<ffrt_queue_task>(task->qos_, task);
    }
}

FFRT_ALWAYS_INLINE
void DfxWatchPoint::AfterQueueBatchExecuteExtd(QueueTask* task) {}

FFRT_NOINLINE
void DfxWatchPoint::OnQueueTaskMemFreeExtd(QueueTask* task)
{
#ifdef FFRT_ASYNC_STACKTRACE
    FFRTReleaseStackId(task->stackId);
#endif
}

FFRT_NOINLINE
void DfxWatchPoint::OnUVTaskSubmitExtd(UVTask* task)
{
    FFRTTraceRecord::TaskSubmit<ffrt_uv_task>(task->qos_);
}

FFRT_NOINLINE
void DfxWatchPoint::BeforeUVTaskExecuteExtd(UVTask* task)
{
    FFRTTraceRecord::TaskExecute<ffrt_uv_task>(task->qos_);
}

FFRT_NOINLINE
void DfxWatchPoint::AfterUVTaskFinishExtd(UVTask* task)
{
    FFRTTraceRecord::TaskDone<ffrt_uv_task>(task->qos_);
}

FFRT_NOINLINE
void DfxWatchPoint::OnCoTaskSwitchInExtd(CoTask* task)
{
#ifdef FFRT_ENABLE_HITRACE_CHAIN
    if (task->traceId_.valid == HITRACE_ID_VALID) {
        FFRTFacade::GetTraceChainAdapter().HiTraceChainRestoreId(&task->traceId_);
    }
#endif
#ifdef FFRT_ASYNC_STACKTRACE
    FFRTSetStackId(task->stackId);
#endif
    FFRTTraceRecord::TaskRun(task->qos_, task);
}

FFRT_ALWAYS_INLINE
void DfxWatchPoint::OnCoTaskSwitchOutExtd(CoTask* task)
{
#ifdef FFRT_ENABLE_HITRACE_CHAIN
    task->traceId_ = FFRTFacade::GetTraceChainAdapter().HiTraceChainGetId();
    if (task->traceId_.valid == HITRACE_ID_VALID) {
        FFRTFacade::GetTraceChainAdapter().HiTraceChainClearId();
    }
#endif
}

FFRT_ALWAYS_INLINE
void DfxWatchPoint::BeforeCoTaskBlockExtd(CoTask* task) {}

FFRT_NOINLINE
void DfxWatchPoint::OnCoTaskBlockExtd(int qos, ffrt_executor_task_type_t type)
{
    if (type == ffrt_normal_task) {
        FFRTTraceRecord::TaskCoSwitchAdd(qos);
    }
}

FFRT_NOINLINE
void DfxWatchPoint::OnCoTaskFastPathWakeExtd(CoTask* task)
{
    if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
        FFRT_WAKE_TRACER(task->gid);
    }
}

FFRT_NOINLINE
void DfxWatchPoint::BeforeCoTaskWakeExtd(CoTask* task)
{
    FFRTTraceRecord::TaskCoSwitchDel(task);
    if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
        FFRT_WAKE_TRACER(task->gid);
    }
}

FFRT_NOINLINE
void DfxWatchPoint::OnUVTaskPushToWaitingQueueExtd(UVTask* task)
{
    FFRTTraceRecord::TaskEnqueue<ffrt_uv_task>(task->qos_);
}

FFRT_NOINLINE
void DfxWatchPoint::BeforeWorkerExecuteTaskExtd(CPUWorker* worker, TaskBase* task)
{
#ifdef FFRT_SEND_EVENT
    worker->startExecuteTime_ = TimeStamp();
    if (task->type == ffrt_normal_task || task->type == ffrt_queue_task) {
        worker->cacheLabel = task->GetLabel();
    }
#endif
}

FFRT_NOINLINE
void DfxWatchPoint::AfterWorkerExecuteTaskExtd(CPUWorker* worker, bool isNotUV)
{
#ifdef FFRT_SEND_EVENT
    uint64_t execDur = ((TimeStamp() - worker->startExecuteTime_) / worker->cacheFreq);
    TaskBlockInfoReport(execDur, isNotUV ? worker->cacheLabel : "uv_task", worker->cacheQos, worker->cacheFreq);
#endif
}

FFRT_ALWAYS_INLINE
void DfxWatchPoint::OnAsyncCbConstructExtd(HiTraceIdStruct* traceId)
{
#ifdef FFRT_ENABLE_HITRACE_CHAIN
    if (FFRTFacade::GetTraceChainAdapter().HiTraceChainGetId().valid == HITRACE_ID_VALID) {
        *traceId = FFRTFacade::GetTraceChainAdapter().HiTraceChainCreateSpan();
    }
#endif
}

FFRT_ALWAYS_INLINE
void DfxWatchPoint::BeforeAsyncCbExecuteExtd(HiTraceIdStruct* traceId)
{
#ifdef FFRT_ENABLE_HITRACE_CHAIN
    if (traceId->valid == HITRACE_ID_VALID) {
        FFRTFacade::GetTraceChainAdapter().HiTraceChainRestoreId(traceId);
    }
#endif
}

FFRT_ALWAYS_INLINE
void DfxWatchPoint::AfterAsyncCbExecuteExtd(HiTraceIdStruct* traceId)
{
#ifdef FFRT_ENABLE_HITRACE_CHAIN
    if (traceId->valid == HITRACE_ID_VALID) {
        FFRTFacade::GetTraceChainAdapter().HiTraceChainClearId();
    }
#endif
}

} // namespace ffrt