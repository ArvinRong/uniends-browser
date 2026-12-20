/* Extract the target pthread initializer with objcopy. No target execution. */
#include <pthread.h>
_Static_assert(_Alignof(pthread_mutex_t) <= _Alignof(long), "gpgrt_lock_t alignment is insufficient");
pthread_mutex_t bb10_lock __attribute__((section(".bb10_mutex"))) = PTHREAD_MUTEX_INITIALIZER;
