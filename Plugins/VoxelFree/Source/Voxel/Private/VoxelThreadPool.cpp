// Copyright Voxel Plugin SAS. All Rights Reserved.

#include "VoxelThreadPool.h"
#include "VoxelQueuedWork.h"
#include "VoxelMinimal.h"
#include "IVoxelPool.h"

#include "HAL/Event.h"
#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include "Misc/ScopeLock.h"
#include "Misc/ScopeExit.h"
#include "Async/TaskGraphInterfaces.h"

DECLARE_DWORD_COUNTER_STAT(TEXT("VoxelThreadPoolDummyCounter"), STAT_VoxelThreadPoolDummyCounter, STATGROUP_ThreadPoolAsyncTasks);
DECLARE_DWORD_COUNTER_STAT(TEXT("Recomputed Voxel Tasks Priorities"), STAT_RecomputedVoxelTasksPriorities, STATGROUP_VoxelCounters);

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

FVoxelQueuedThreadPoolStats& FVoxelQueuedThreadPoolStats::Get()
{
	static FVoxelQueuedThreadPoolStats Stats;
	return Stats;
}

void FVoxelQueuedThreadPoolStats::Report(FName Name, double Time)
{
	FScopeLock Lock(&Section);
	Times.FindOrAdd(Name) += Time;
}

void FVoxelQueuedThreadPoolStats::LogTimes() const
{
	FScopeLock Lock(&Section);
	LOG_VOXEL(Log, TEXT("#############################################"));
	LOG_VOXEL(Log, TEXT("########## Voxel Thread Pool Stats ##########"));
	LOG_VOXEL(Log, TEXT("#############################################"));
	for (const auto& It : Times)
	{
		LOG_VOXEL(Log, TEXT("%s: %fs"), *It.Key.ToString(), It.Value);
	}
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

class FScopeLockWithStats
{
public:
	FScopeLockWithStats(FCriticalSection& InSynchObject)
		: SynchObject(InSynchObject)
	{
		VOXEL_ASYNC_SCOPE_COUNTER("Lock");
		SynchObject.Lock();
	}
	~FScopeLockWithStats()
	{
		VOXEL_ASYNC_SCOPE_COUNTER("Unlock");
		SynchObject.Unlock();
	}

private:
	FCriticalSection& SynchObject;
};

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

class VOXEL_API FVoxelQueuedThread : public FRunnable
{
public:
	const FString ThreadName;
	FVoxelQueuedThreadPool* const ThreadPool;
	/** The event that tells the thread there is work to do. */
	FEvent* const DoWorkEvent;

	FVoxelQueuedThread(FVoxelQueuedThreadPool* Pool, const FString& ThreadName, uint32 StackSize, EThreadPriority ThreadPriority);
	~FVoxelQueuedThread();

	//~ Begin FRunnable Interface
	virtual uint32 Run() override;
	//~ End FRunnable Interface

private:
	/** If true, the thread should exit. */
	FThreadSafeBool TimeToDie;
	/** The work this thread is doing. */
	TAtomic<IVoxelQueuedWork*> QueuedWork;

	const TUniquePtr<FRunnableThread> Thread;
};

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

FVoxelQueuedThread::FVoxelQueuedThread(FVoxelQueuedThreadPool* Pool, const FString& ThreadName, uint32 StackSize, EThreadPriority ThreadPriority)
	: ThreadName(ThreadName)
	, ThreadPool(Pool)
	, DoWorkEvent(FPlatformProcess::GetSynchEventFromPool()) // Create event BEFORE thread
	, TimeToDie(false) // BEFORE creating thread
	, QueuedWork(nullptr)
	, Thread(FRunnableThread::Create(this, *ThreadName, StackSize, ThreadPriority, FPlatformAffinity::GetPoolThreadMask()))
{
	check(Thread.IsValid());
}

FVoxelQueuedThread::~FVoxelQueuedThread()
{
	// Tell the thread it needs to die
	TimeToDie = true;
	// Trigger the thread so that it will come out of the wait state if
	// it isn't actively doing work
	DoWorkEvent->Trigger();
	// If waiting was specified, wait the amount of time. If that fails,
	// brute force kill that thread. Very bad as that might leak.
	Thread->WaitForCompletion();
	// Clean up the event
	FPlatformProcess::ReturnSynchEventToPool(DoWorkEvent);
}

uint32 FVoxelQueuedThread::Run()
{
	while (!TimeToDie)
	{
		// This will force sending the stats packet from the previous frame.
		SET_DWORD_STAT(STAT_VoxelThreadPoolDummyCounter, 0);
		// We need to wait for shorter amount of time
		bool bContinueWaiting = true;
		while (bContinueWaiting)
		{
			VOXEL_ASYNC_VERBOSE_SCOPE_COUNTER("FVoxelQueuedThread::Run.WaitForWork");
			
			// Wait for some work to do
			bContinueWaiting = !DoWorkEvent->Wait(10);
		}

		if (!TimeToDie)
		{
			IVoxelQueuedWork* LocalQueuedWork = ThreadPool->ReturnToPoolOrGetNextJob(this);

			while (LocalQueuedWork)
			{
				const FName Name = LocalQueuedWork->Name;
				
				const double StartTime = FPlatformTime::Seconds();
				
				LocalQueuedWork->DoThreadedWork();
				// IMPORTANT: LocalQueuedWork should be considered as deleted after this line
				
				const double EndTime = FPlatformTime::Seconds();

				FVoxelQueuedThreadPoolStats::Get().Report(Name, EndTime - StartTime);
				
				LocalQueuedWork = ThreadPool->ReturnToPoolOrGetNextJob(this);
			}
		}
	}
	return 0;
}

///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

FVoxelQueuedThreadPoolSettings::FVoxelQueuedThreadPoolSettings(
	const FString& PoolName, 
	uint32 NumThreads, 
	uint32 StackSize, 
	EThreadPriority ThreadPriority, 
	bool bConstantPriorities)
	: PoolName(PoolName)
	, NumThreads(NumThreads)
	, StackSize(StackSize)
	, ThreadPriority(ThreadPriority)
	, bConstantPriorities(bConstantPriorities)
{
}

inline TArray<TUniquePtr<FVoxelQueuedThread>> CreateThreads(FVoxelQueuedThreadPool* Pool)
{
	UE::Trace::ThreadGroupBegin(TEXT("VoxelThreadPool"));
	ON_SCOPE_EXIT
	{
		UE::Trace::ThreadGroupEnd();
	};
	
	auto& Settings = Pool->Settings;
	const uint32 NumThreads = Settings.NumThreads;
	
	TArray<TUniquePtr<FVoxelQueuedThread>> Threads;
	Threads.Reserve(NumThreads);
	for (uint32 ThreadIndex = 0; ThreadIndex < NumThreads; ThreadIndex++)
	{
		const FString Name = FString::Printf(TEXT("%s Thread %d"), *Settings.PoolName, ThreadIndex);
		Threads.Add(MakeUnique<FVoxelQueuedThread>(Pool, Name, Settings.StackSize, Settings.ThreadPriority));
	}
	return Threads;
}

FVoxelQueuedThreadPool::FVoxelQueuedThreadPool(const FVoxelQueuedThreadPoolSettings& Settings)
	: Settings(Settings)
	, AllThreads(CreateThreads(this))
{
	QueuedThreads.Reserve(Settings.NumThreads);
	for (auto& Thread : AllThreads) 
	{
		QueuedThreads.Add(Thread.Get());
	}
}

TVoxelSharedRef<FVoxelQueuedThreadPool> FVoxelQueuedThreadPool::Create(const FVoxelQueuedThreadPoolSettings& Settings)
{
	const auto Pool = TVoxelSharedRef<FVoxelQueuedThreadPool>(new FVoxelQueuedThreadPool(Settings));

	TFunction<void()> ShutdownCallback = [WeakPool = MakeVoxelWeakPtr(Pool)]()
	{
		auto PoolPtr = WeakPool.Pin();
		if (PoolPtr.IsValid())
		{
			PoolPtr->AbandonAllTasks();
		}
	};
	FTaskGraphInterface::Get().AddShutdownCallback(ShutdownCallback);

	return Pool;
}

FVoxelQueuedThreadPool::~FVoxelQueuedThreadPool()
{
	if (!TimeToDie)
	{
		AbandonAllTasks();
	}
}

inline uint32 AddPriorityOffset(uint32 Priority, int32 PriorityOffset)
{
	return FMath::Clamp<int64>(int64(Priority) + PriorityOffset, MIN_uint32, MAX_uint32);
}

FORCEINLINE void FVoxelQueuedThreadPool::FQueuedWorkInfo::RecomputePriority(double Time)
{
	Priority = AddPriorityOffset(Work->GetPriority(), PriorityOffset);
	NextPriorityUpdateTime = Time + Work->PriorityDuration;
}

// Local patch (StellarEra): TArray heap with this predicate keeps the highest priority at HeapTop.
struct FVoxelQueuedWorkHigherPriority
{
	template<typename T>
	FORCEINLINE bool operator()(const T& A, const T& B) const
	{
		return A.GetPriority() > B.GetPriority();
	}
};

void FVoxelQueuedThreadPool::AddQueuedWork(IVoxelQueuedWork* InQueuedWork, uint32 PriorityCategory, int32 PriorityOffset)
{
	VOXEL_FUNCTION_COUNTER();
	
	check(IsInGameThread());
	check(InQueuedWork);

	if (TimeToDie)
	{
		InQueuedWork->Abandon();
		return;
	}

	FQueuedWorkInfo WorkInfo;
	{
		VOXEL_SCOPE_COUNTER("Compute Priority");
		WorkInfo = FQueuedWorkInfo(InQueuedWork, PriorityCategory, PriorityOffset);
		// Local patch (StellarEra): compute outside the lock so the heap can be ordered on insert.
		WorkInfo.RecomputePriority(FPlatformTime::Seconds());
	}

	{
		VOXEL_SCOPE_COUNTER("Lock");
		Section.Lock();
	}
	{
		VOXEL_SCOPE_COUNTER("Add Work");
		if (Settings.bConstantPriorities)
		{
			StaticQueuedWorks.push(WorkInfo);
		}
		else
		{
			NextPriorityRefreshTime = QueuedWorks.Num() == 0
				? WorkInfo.NextPriorityUpdateTime
				: FMath::Min(NextPriorityRefreshTime, WorkInfo.NextPriorityUpdateTime);
			QueuedWorks.HeapPush(WorkInfo, FVoxelQueuedWorkHigherPriority());
		}
	}

	{
		VOXEL_SCOPE_COUNTER("Wake up threads");
		for (auto* QueuedThread : QueuedThreads)
		{
			QueuedThread->DoWorkEvent->Trigger();
		}
		QueuedThreads.Reset();
	}
	
	{
		VOXEL_SCOPE_COUNTER("Unlock");
		Section.Unlock();
	}
}

void FVoxelQueuedThreadPool::AddQueuedWorks(const TArray<IVoxelQueuedWork*>& InQueuedWorks, uint32 PriorityCategory, int32 PriorityOffset)
{
	VOXEL_FUNCTION_COUNTER();
	
	check(IsInGameThread());

	if (TimeToDie)
	{
		for (auto* InQueuedWork : InQueuedWorks)
		{
			InQueuedWork->Abandon();
		}
		return;
	}

	// Local patch (StellarEra): priorities computed outside the lock; workers only wait for Append + Heapify.
	TArray<FQueuedWorkInfo> NewWorkInfos;
	double MinNextUpdateTime = MAX_dbl;
	{
		VOXEL_SCOPE_COUNTER("Compute Priorities");
		const double Time = FPlatformTime::Seconds();
		NewWorkInfos.Reserve(InQueuedWorks.Num());
		for (auto* InQueuedWork : InQueuedWorks)
		{
			FQueuedWorkInfo& WorkInfo = NewWorkInfos.Emplace_GetRef(InQueuedWork, PriorityCategory, PriorityOffset);
			WorkInfo.RecomputePriority(Time);
			MinNextUpdateTime = FMath::Min(MinNextUpdateTime, WorkInfo.NextPriorityUpdateTime);
		}
	}

	{
		VOXEL_SCOPE_COUNTER("Lock");
		Section.Lock();
	}

	{
		VOXEL_SCOPE_COUNTER("Add Works");
		if (Settings.bConstantPriorities)
		{
			for (const FQueuedWorkInfo& WorkInfo : NewWorkInfos)
			{
				StaticQueuedWorks.push(WorkInfo);
			}
		}
		else if (NewWorkInfos.Num() > 0)
		{
			NextPriorityRefreshTime = QueuedWorks.Num() == 0
				? MinNextUpdateTime
				: FMath::Min(NextPriorityRefreshTime, MinNextUpdateTime);
			QueuedWorks.Append(MoveTemp(NewWorkInfos));
			QueuedWorks.Heapify(FVoxelQueuedWorkHigherPriority());
		}
	}

	{
		VOXEL_SCOPE_COUNTER("Wake up threads");
		for (auto* QueuedThread : QueuedThreads)
		{
			QueuedThread->DoWorkEvent->Trigger();
		}
		QueuedThreads.Reset();
	}

	{
		VOXEL_SCOPE_COUNTER("Unlock");
		Section.Unlock();
	}
}

IVoxelQueuedWork* FVoxelQueuedThreadPool::ReturnToPoolOrGetNextJob(FVoxelQueuedThread* InQueuedThread)
{
	VOXEL_ASYNC_FUNCTION_COUNTER();

	check(InQueuedThread);

	FScopeLockWithStats Lock(Section);

	if (QueuedWorks.Num() > 0)
	{
		check(!Settings.bConstantPriorities);
		check(!TimeToDie);

		// Local patch (StellarEra): the original rescanned the whole queue on every pop (O(N) under the lock,
		// one GetPriority per task). Now priorities are refreshed in one pass once the earliest one expires
		// (~every PriorityDuration), then popped from the heap in O(log N).
		const double Time = FPlatformTime::Seconds();
		if (NextPriorityRefreshTime < Time)
		{
			VOXEL_ASYNC_SCOPE_COUNTER("Voxel Thread Pool Recompute Priorities");

			int32 NumRecomputed = 0;
			double MinNextUpdateTime = MAX_dbl;
			for (FQueuedWorkInfo& WorkInfo : QueuedWorks)
			{
				if (WorkInfo.NextPriorityUpdateTime < Time)
				{
					NumRecomputed++;
					WorkInfo.RecomputePriority(Time);
				}
				MinNextUpdateTime = FMath::Min(MinNextUpdateTime, WorkInfo.NextPriorityUpdateTime);
			}
			NextPriorityRefreshTime = MinNextUpdateTime;
			QueuedWorks.Heapify(FVoxelQueuedWorkHigherPriority());

			INC_DWORD_STAT_BY(STAT_RecomputedVoxelTasksPriorities, NumRecomputed);
		}

		FQueuedWorkInfo Best;
		QueuedWorks.HeapPop(Best, FVoxelQueuedWorkHigherPriority(), EAllowShrinking::No);
		auto* Work = Best.Work;
		check(Work);
		return Work;
	}
	else if (!StaticQueuedWorks.empty())
	{
		check(Settings.bConstantPriorities);
		auto* Work = StaticQueuedWorks.top().Work;
		StaticQueuedWorks.pop();
		check(Work);
		return Work;
	}
	else
	{
		QueuedThreads.Add(InQueuedThread);
		return nullptr;
	}
}

void FVoxelQueuedThreadPool::AbandonAllTasks()
{
	VOXEL_ASYNC_FUNCTION_COUNTER();
	
	ensure(!TimeToDie);
	
	{
		FScopeLockWithStats Lock(Section);
		TimeToDie = true;
		// Clean up all queued objects
		for (auto& WorkInfo : QueuedWorks)
		{
			WorkInfo.Work->Abandon();
		}
		QueuedWorks.Reset();
		while (!StaticQueuedWorks.empty())
		{
			StaticQueuedWorks.top().Work->Abandon();
			StaticQueuedWorks.pop();
		}
	}
	// Wait for all threads to finish up
	while (true)
	{
		{
			FScopeLockWithStats Lock(Section);
			if (AllThreads.Num() == QueuedThreads.Num())
			{
				break;
			}
		}
		FPlatformProcess::Sleep(0.0f);
	}
}
