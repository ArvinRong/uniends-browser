#ifndef BB10_LOOP_PROFILE_H
#define BB10_LOOP_PROFILE_H

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

typedef struct {
    long long wall_us;
    long long cpu_us;
} BB10LoopSample;

static inline long long bb10_loop_clock_us(clockid_t clock_id)
{
    struct timespec current;
    return clock_gettime(clock_id,&current) ? 0 :
        (long long)current.tv_sec*1000000 + current.tv_nsec/1000;
}

static inline BB10LoopSample bb10_loop_sample(void)
{
    BB10LoopSample sample={0,0};
    if(getenv("BB10_RESEARCH_LOOP_PROFILE")){
        sample.wall_us=bb10_loop_clock_us(CLOCK_MONOTONIC);
        sample.cpu_us=bb10_loop_clock_us(CLOCK_THREAD_CPUTIME_ID);
    }
    return sample;
}

static inline void bb10_loop_report(const char* stage,BB10LoopSample sample)
{
    if(!sample.wall_us)return;
    const long long elapsed=bb10_loop_clock_us(CLOCK_MONOTONIC)-sample.wall_us;
    if(elapsed<8000)return;
    const long long cpu=sample.cpu_us?bb10_loop_clock_us(CLOCK_THREAD_CPUTIME_ID)-sample.cpu_us:-1;
    char line[192];
    const int length=snprintf(line,sizeof(line),
        "LOOP_STALL stage=%s begin_us=%lld elapsed_us=%lld cpu_us=%lld\n",
        stage,sample.wall_us,elapsed,cpu);
    if(length>0 && length<(int)sizeof(line))(void)write(STDOUT_FILENO,line,length);
}

#ifdef __cplusplus
class BB10LoopScope {
public:
    explicit BB10LoopScope(const char* stage) : m_stage(stage),m_sample(bb10_loop_sample()) { }
    ~BB10LoopScope() { bb10_loop_report(m_stage,m_sample); }
private:
    const char* m_stage;
    BB10LoopSample m_sample;
};
#endif
#endif
