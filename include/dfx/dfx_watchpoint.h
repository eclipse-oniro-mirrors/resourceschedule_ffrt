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

#ifndef FFRT_DFX_WATCHPOINT_H
#define FFRT_DFX_WATCHPOINT_H

#include <atomic>
#include <string>

#include "internal_inc/types.h"
#include "internal_inc/osal.h"
#include "dfx/trace/ffrt_trace.h"
#include "dfx/trace_record/ffrt_trace_record.h"
#include "tm/cpu_task.h"
#include "tm/uv_task.h"
#include "tm/queue_task.h"

namespace ffrt {
// forward declarations to minimize coupling
class CPUWorker;
struct HiTraceIdStruct;

constexpr char BLOCK_CAUSE_SUBMIT_DEPENDENCY[] = "dep";
constexpr char BLOCK_CAUSE_WAIT_CHILD[] = "chd";
constexpr char BLOCK_CAUSE_WAIT_DATA[] = "dat";
constexpr char BLOCK_CAUSE_WAIT_FD[] = "fd";
constexpr char BLOCK_CAUSE_MUTEX[] = "mtx";
constexpr char BLOCK_CAUSE_SHARED_MUTEX[] = "smx";
constexpr char BLOCK_CAUSE_SLEEP[] = "slp";
constexpr char BLOCK_CAUSE_YIELD[] = "yld";
constexpr char BLOCK_CAUSE_CV_WAIT[] = "cnd";
constexpr char BLOCK_CAUSE_CV_TIMED_WAIT[] = "cnt";

/* DFX watch point declarations: (name, params, args) */
#define DFX_WATCH_POINTS \
    DFX_WATCH_POINT_DECLARE(OnNormalTaskSubmit, (CPUEUTask* task, const task_attr_private* attr), (task, attr)) \
    DFX_WATCH_POINT_DECLARE(OnNormalTaskSubmitFailed, (CPUEUTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(BeforeNormalTaskExecuteThreadMode, (CPUEUTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(BeforeNormalTaskExecuteCoroutineMode, (CPUEUTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(AfterNormalTaskFinish, (CPUEUTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(OnNormalTaskMemFree, (CPUEUTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(OnQueueTaskSubmit, (QueueTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(BeforeQueueTaskExecute, (QueueTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(AfterQueueTaskExecute, (QueueTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(AfterQueueBatchExecute, (QueueTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(OnQueueTaskMemFree, (QueueTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(OnUVTaskSubmit, (UVTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(BeforeUVTaskExecute, (UVTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(AfterUVTaskFinish, (UVTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(OnCoTaskSwitchIn, (CoTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(OnCoTaskSwitchOut, (CoTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(BeforeCoTaskBlock, (CoTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(OnCoTaskBlock, (int qos, ffrt_executor_task_type_t type), (qos, type)) \
    DFX_WATCH_POINT_DECLARE(OnCoTaskFastPathWake, (CoTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(BeforeCoTaskWake, (CoTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(OnUVTaskPushToWaitingQueue, (UVTask* task), (task)) \
    DFX_WATCH_POINT_DECLARE(BeforeWorkerExecuteTask, (CPUWorker* worker, TaskBase* task), (worker, task)) \
    DFX_WATCH_POINT_DECLARE(AfterWorkerExecuteTask, (CPUWorker* worker, bool isNotUV), (worker, isNotUV)) \
    DFX_WATCH_POINT_DECLARE(OnAsyncCbConstruct, (HiTraceIdStruct* traceId), (traceId)) \
    DFX_WATCH_POINT_DECLARE(BeforeAsyncCbExecute, (HiTraceIdStruct* traceId), (traceId)) \
    DFX_WATCH_POINT_DECLARE(AfterAsyncCbExecute, (HiTraceIdStruct* traceId), (traceId))

class DfxWatchPoint {
/* API of DfxWatchPoint */
public:
#define DFX_WATCH_POINT_DECLARE(name, params, args) \
    static FFRT_INLINE \
    void name params \
    { \
        name##Lite args; \
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_BETA)) { \
            name##Extd args; \
        } \
    }

    DFX_WATCH_POINTS

#undef DFX_WATCH_POINT_DECLARE

    template<ffrt_executor_task_type_t type>
    static FFRT_INLINE void OnTaskPushToSched(TaskBase* task)
    {
        OnTaskPushToSchedLite<type>(task);
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_BETA)) {
            OnTaskPushToSchedExtd<type>(task);
        }
    }

    template<const auto& cause>
    static FFRT_INLINE void CoTaskBlockCause(const uint64_t gid)
    {
        CoTaskBlockCauseLite<cause>(gid);
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_BETA)) {
            CoTaskBlockCauseExtd<cause>(gid);
        }
    }

/* Extd implementations enabled for Beta only */
private:
#define DFX_WATCH_POINT_DECLARE(name, params, args) \
    static FFRT_NOINLINE void name##Extd params \
    ;

    DFX_WATCH_POINTS

#undef DFX_WATCH_POINT_DECLARE

    template<ffrt_executor_task_type_t type>
    static FFRT_NOINLINE void OnTaskPushToSchedExtd(TaskBase* task)
    {
        FFRTTraceRecord::TaskEnqueue<type>(task->qos_);
    }

    template<const auto& cause>
    static FFRT_NOINLINE void CoTaskBlockCauseExtd(const uint64_t gid)
    {
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
            FFRT_BLOCK_TRACER(gid, cause);
        }
    }

/* Lite implementations enabled for both Commercial and Beta */
private:
    static FFRT_INLINE void OnNormalTaskSubmitLite(CPUEUTask* task, const task_attr_private* attr)
    {}

    static FFRT_INLINE void OnNormalTaskSubmitFailedLite(CPUEUTask* task)
    {}

    static FFRT_INLINE void BeforeNormalTaskExecuteThreadModeLite(CPUEUTask* task)
    {}

    static FFRT_INLINE void BeforeNormalTaskExecuteCoroutineModeLite(CPUEUTask* task)
    {}

    static FFRT_INLINE void AfterNormalTaskFinishLite(CPUEUTask* task)
    {
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
            FFRT_TASKDONE_MARKER(task->gid);
        }
    }

    static FFRT_INLINE void OnNormalTaskMemFreeLite(CPUEUTask* task)
    {}

    static FFRT_INLINE void OnQueueTaskSubmitLite(QueueTask* task)
    {}

    static FFRT_INLINE void BeforeQueueTaskExecuteLite(QueueTask* task)
    {}

    static FFRT_INLINE void AfterQueueTaskExecuteLite(QueueTask* task)
    {}

    static FFRT_INLINE void AfterQueueBatchExecuteLite(QueueTask* task)
    {
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
            FFRT_TASKDONE_MARKER(task->gid);
        }
    }

    static FFRT_INLINE void OnQueueTaskMemFreeLite(QueueTask* task)
    {}

    static FFRT_INLINE void OnUVTaskSubmitLite(UVTask* task)
    {}

    static FFRT_INLINE void BeforeUVTaskExecuteLite(UVTask* task)
    {
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
            FFRT_TASK_BEGIN("ex_task", task->gid);
        }
    }

    static FFRT_INLINE void AfterUVTaskFinishLite(UVTask* task)
    {
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
            FFRT_TASK_END();
            FFRT_TASKDONE_MARKER(task->gid);
        }
    }

    static FFRT_INLINE void OnCoTaskSwitchInLite(CoTask* task)
    {
        // flags may be updated concurrently by other worker threads on co-switch,
        // use atomic RMW so the read-modify-write does not race (and lose updates).
        if FFRT_UNLIKELY(IsFFRTTraceEnable()) { // update ffrt trace tag enable before coswitch
            UpdateFlags(FLAG_TRACE, FLAG_TRACE);
            FFRT_TASK_BEGIN(task->label.c_str(), task->gid);
        } else {
            UpdateFlags(FLAG_TRACE, 0);
        }
    }

    static FFRT_INLINE void OnCoTaskSwitchOutLite(CoTask* task)
    {
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
            FFRT_TASK_END();
        }
    }

    static FFRT_INLINE void BeforeCoTaskBlockLite(CoTask* task)
    {
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
            FFRT_BLOCK_MARKER(task->gid);
        }
    }

    static FFRT_INLINE void OnCoTaskBlockLite(int qos, ffrt_executor_task_type_t type)
    {}

    static FFRT_INLINE void OnCoTaskFastPathWakeLite(CoTask* task)
    {}

    static FFRT_INLINE void BeforeCoTaskWakeLite(CoTask* task)
    {}

    static FFRT_INLINE void OnUVTaskPushToWaitingQueueLite(UVTask* task)
    {}

    static FFRT_INLINE void BeforeWorkerExecuteTaskLite(CPUWorker* worker, TaskBase* task)
    {}

    static FFRT_INLINE void AfterWorkerExecuteTaskLite(CPUWorker* worker, bool isNotUV)
    {}

    static FFRT_INLINE void OnAsyncCbConstructLite(HiTraceIdStruct* traceId)
    {}

    static FFRT_INLINE void BeforeAsyncCbExecuteLite(HiTraceIdStruct* traceId)
    {}

    static FFRT_INLINE void AfterAsyncCbExecuteLite(HiTraceIdStruct* traceId)
    {}

    template<ffrt_executor_task_type_t type>
    static FFRT_INLINE void OnTaskPushToSchedLite(TaskBase* task)
    {
        if (FFRT_UNLIKELY(ReadFlags() & FLAG_TRACE)) {
            FFRT_READY_MARKER(task->gid);
        }
    }

    template<const auto& cause>
    static FFRT_INLINE void CoTaskBlockCauseLite(const uint64_t gid)
    {}

private:
    // Atomically test flags. A byte load would tear when another thread does a
    // wider read-modify-write on the same word, so always load the whole word.
    static FFRT_INLINE uint32_t ReadFlags()
    {
        return m_globalFlags.load(std::memory_order_relaxed);
    }

    // Atomically set/clear the given mask bits, leaving other bits untouched.
    static FFRT_INLINE void UpdateFlags(uint32_t mask, uint32_t value)
    {
        (void)m_globalFlags.fetch_and(~mask, std::memory_order_relaxed);
        (void)m_globalFlags.fetch_or(value, std::memory_order_relaxed);
    }

    static FFRT_INLINE void SetVersion(bool isBeta)
    {
        UpdateFlags(FLAG_BETA | FLAG_TRACE, isBeta ? (FLAG_BETA | FLAG_TRACE) : 0);
    }

    friend class FFRTFacade;
    static constexpr uint32_t FLAG_BETA = 1 << 0;
    static constexpr uint32_t FLAG_TRACE = 1 << 1;
    static std::atomic<uint32_t> m_globalFlags;
};

} // namespace ffrt

#endif // FFRT_DFX_WATCHPOINT_H