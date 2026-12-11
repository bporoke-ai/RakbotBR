/* Local-only memory test; no game protocol, Internet sockets or accounts. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define MAX 200
#define LIMIT (4UL*1024*1024)
static volatile sig_atomic_t stopping;
static void stop(int s) { (void)s; stopping=1; }
static long metric(pid_t pid, const char *name) {
    char path[80], line[256]; long value=-1;
    snprintf(path,sizeof(path),"/proc/%ld/smaps_rollup",(long)pid);
    FILE *f=fopen(path,"r"); if(!f) return -1;
    size_t n=strlen(name);
    while(fgets(line,sizeof(line),f)) if(!strncmp(line,name,n)) { if(sscanf(line+n,"%ld",&value)!=1) value=-1; break; }
    fclose(f); return value;
}
static int number(const char *s, long min, long max) {
    char *end; errno=0; long v=strtol(s,&end,10);
    return errno || *end || end==s || v<min || v>max ? -1 : (int)v;
}
int main(int argc,char **argv) {
    int count=argc>1?number(argv[1],1,MAX):-1;
    int seconds=argc>2?number(argv[2],0,3600):0;
    if(count<1||seconds<0||argc>3) { fprintf(stderr,"usage: cbt2_local COUNT [SECONDS; 0=until stopped]\n"); return 2; }
    struct rlimit lim={LIMIT,LIMIT};
    if(setrlimit(RLIMIT_AS,&lim)) { perror("setrlimit"); return 2; }
    signal(SIGTERM,stop); signal(SIGINT,stop); signal(SIGPIPE,SIG_IGN);
    pid_t pids[MAX]; int fds[MAX], started=0, failed=0;
    for(int i=0;i<count && !stopping;i++) {
        int pair[2]; if(socketpair(AF_UNIX,SOCK_STREAM,0,pair)) { failed=1; break; }
        pid_t pid=fork();
        if(pid<0) { close(pair[0]); close(pair[1]); failed=1; break; }
        if(!pid) {
            signal(SIGTERM,SIG_DFL); signal(SIGINT,SIG_DFL);
            close(pair[0]); for(int j=0;j<started;j++) close(fds[j]);
            unsigned char byte;
            while(read(pair[1],&byte,1)==1) { if(write(pair[1],&byte,1)!=1) break; }
            close(pair[1]); _exit(0);
        }
        close(pair[1]); pids[started]=pid; fds[started++]=pair[0];
    }
    for(int tick=0; !stopping && !failed && (!seconds || tick<seconds); tick++) {
        for(int i=0;i<started && !stopping;i++) {
            unsigned char b=42;
            if(write(fds[i],&b,1)!=1 || read(fds[i],&b,1)!=1 || b!=42) { failed=1; break; }
        }
        if(failed||stopping) break;
        if(tick%5==0 || (seconds && tick==seconds-1)) {
            long rss=0,pss=0,maxrss=0; int measured=0;
            for(int i=0;i<started;i++) {
                long r=metric(pids[i],"Rss:"), p=metric(pids[i],"Pss:");
                if(r<0||p<0) continue;
                measured++; rss+=r; pss+=p; if(r>maxrss)maxrss=r;
                if(r>4096) failed=1;
            }
            printf("{\"clients\":%d,\"requested\":%d,\"measured\":%d,\"rss_kib\":%ld,\"pss_kib\":%ld,\"max_rss_kib\":%ld,\"parent_rss_kib\":%ld,\"limit_as_kib\":4096}\n",started,count,measured,rss,pss,maxrss,metric(getpid(),"Rss:")); fflush(stdout);
            if(measured!=started) failed=1;
        }
        struct timespec delay={1,0}; nanosleep(&delay,NULL);
    }
    for(int i=0;i<started;i++) close(fds[i]);
    for(int i=0;i<started;i++) { kill(pids[i],SIGTERM); while(waitpid(pids[i],NULL,0)<0&&errno==EINTR){} }
    if(failed) fprintf(stderr,"Local test failed: incomplete launch, IPC or memory measurement.\n");
    return failed?1:0;
}
