#define NOMINMAX
#include <windows.h>
#include <atomic>

namespace cpv {
// The system pool keeps threads warm between files without owning any
// thread after the module unloads. This work item belongs to one call.
// A worker can only consume its own slot. No callback can outlive the
// stack, the borrowed pixel buffers or the loaded thumbnail extension.
void run_decode_batch(unsigned workers,void* context,void (*run)(void*,unsigned)) noexcept {
    struct Batch {
        void* context;
        void (*call)(void*,unsigned);
        std::atomic<unsigned> next{1};
        static void CALLBACK work(PTP_CALLBACK_INSTANCE,void* opaque,PTP_WORK) noexcept {
            auto& group=*static_cast<Batch*>(opaque);
            group.call(group.context,group.next.fetch_add(1,std::memory_order_relaxed));
        }
    } batch{context,run};
    auto work=CreateThreadpoolWork(Batch::work,&batch,nullptr);
    if(work)for(unsigned i=1;i<workers;++i)SubmitThreadpoolWork(work);
    // The caller drains the same dynamic queue, even on allocation failure.
    run(context,0);
    if(work){
        WaitForThreadpoolWorkCallbacks(work,TRUE);
        CloseThreadpoolWork(work);
    }
}
}
