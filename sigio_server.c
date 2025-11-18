#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define MAX_CLIENTS 256
#define BUF_SZ 4096

static int listen_fd = -1;
static int clients[MAX_CLIENTS];
static _Atomic int client_count = 0;
static volatile sig_atomic_t stop_flag = 0;

static void add_client(int fd){
    for(int i=0;i<MAX_CLIENTS;++i){
        if(clients[i]==-1){ clients[i]=fd; atomic_fetch_add(&client_count,1); return; }
    }
    close(fd);
}
static void remove_client(int fd){
    for(int i=0;i<MAX_CLIENTS;++i){
        if(clients[i]==fd){ clients[i]=-1; atomic_fetch_sub(&client_count,1); break; }
    }
    close(fd);
}
static int arm_sigio_on_fd(int fd){
    int flags=fcntl(fd,F_GETFL);
    if(flags==-1) return -1;
    if(fcntl(fd,F_SETFL,flags|O_NONBLOCK|O_ASYNC)==-1) return -1;
    if(fcntl(fd,F_SETOWN,getpid())==-1) return -1;
    return 0;
}

static void sigio_handler(int signo){
    (void)signo;
    int saved=errno;

    /* accept all */
    for(;;){
        struct sockaddr_in cli; socklen_t len=sizeof(cli);
        int cfd=accept4(listen_fd,(struct sockaddr*)&cli,&len,SOCK_NONBLOCK);
        if(cfd==-1){ if(errno==EAGAIN||errno==EWOULDBLOCK) break; else break; }
        if(arm_sigio_on_fd(cfd)==-1){ close(cfd); continue; }
        add_client(cfd);
    }

    /* drain clients */
    char buf[BUF_SZ];
    for(int i=0;i<MAX_CLIENTS;++i){
        int fd=clients[i]; if(fd==-1) continue;
        for(;;){
            ssize_t n=read(fd,buf,sizeof(buf));
            if(n>0){
                ssize_t off=0;
                while(off<n){
                    ssize_t m=write(fd,buf+off,(size_t)(n-off));
                    if(m>0){ off+=m; continue; }
                    if(m==-1 && (errno==EAGAIN||errno==EWOULDBLOCK)) break;
                    remove_client(fd); goto next_client;
                }
                continue; /* try read more */
            }else if(n==0){ remove_client(fd); break; }
            else{
                if(errno==EAGAIN||errno==EWOULDBLOCK) break;
                remove_client(fd); break;
            }
        }
        next_client: ;
    }

    errno=saved;
}

/* Set stop flag on Ctrl+C / SIGTERM */
static void sig_stop(int signo){ (void)signo; stop_flag = 1; }

static int make_listen_socket(uint16_t port){
    int fd=socket(AF_INET,SOCK_STREAM,0);
    if(fd==-1) return -1;
    int yes=1; setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));

    struct sockaddr_in addr; memset(&addr,0,sizeof(addr));
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=htonl(INADDR_ANY);
    addr.sin_port=htons(port);

    if(bind(fd,(struct sockaddr*)&addr,sizeof(addr))==-1){ close(fd); return -1; }
    if(listen(fd,SOMAXCONN)==-1){ close(fd); return -1; }
    return fd;
}

int main(int argc,char**argv){
    if(argc!=2){ fprintf(stderr,"Usage: %s <port>\n",argv[0]); return 2; }
    uint16_t port=(uint16_t)atoi(argv[1]);
    for(int i=0;i<MAX_CLIENTS;++i) clients[i]=-1;

    listen_fd=make_listen_socket(port);
    if(listen_fd==-1){ perror("listen socket"); return 1; }
    if(arm_sigio_on_fd(listen_fd)==-1){ perror("arm SIGIO on listen fd"); return 1; }

    struct sigaction sa; memset(&sa,0,sizeof(sa));
    sa.sa_handler=sigio_handler; sigemptyset(&sa.sa_mask); sa.sa_flags=SA_RESTART;
    if(sigaction(SIGIO,&sa,NULL)==-1){ perror("sigaction SIGIO"); return 1; }

    struct sigaction sb; memset(&sb,0,sizeof(sb));
    sb.sa_handler=sig_stop; sigemptyset(&sb.sa_mask); sb.sa_flags=0;
    sigaction(SIGINT,&sb,NULL);
    sigaction(SIGTERM,&sb,NULL);

    printf("Signal-driven echo server listening on port %u (PID %ld)\n",(unsigned)port,(long)getpid());

    while(!stop_flag) pause();

    /* graceful close */
    for(int i=0;i<MAX_CLIENTS;++i) if(clients[i]!=-1) close(clients[i]);
    if(listen_fd!=-1) close(listen_fd);
    write(STDOUT_FILENO,"Bye\n",4);
    return 0;
}
