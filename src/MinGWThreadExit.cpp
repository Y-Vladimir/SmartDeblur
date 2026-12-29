// Workaround for GCC of MinGW, it is compiled into the application only with this compiler.
//
// winpthreads destroys the data of a finished thread in the order in which its keys were created. Usually
// libgcc creates its key (memory of all thread_local variables) before libstdc++ creates its own (destructors
// of thread_local objects). So the destructors use memory that is already freed, and Qt crashes at the end of
// a thread. Windows hides this crash, but a lock inside winpthreads stays locked and the process may never exit.
//
// Registering an empty destructor before the first use of thread_local gives the right order

#include <cxxabi.h>

static void _GLIBCXX_CDTOR_CALLABI doNothing(void*) {
}

__attribute__((constructor(101))) static void createKeyOfDestructorsFirst() {
    abi::__cxa_thread_atexit(doNothing, nullptr, nullptr);
}
