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
#define RT_SIG (SIGRTMIN+1)

static int listen_fd = -1;
static int clients[MAX_CLIENTS];
static _Atomic int client_count = 0;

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

static void broadcast(int from_fd, const char* buf, ssize_t n){
    for(int i=0;i<MAX_CLIENTS;++i){
        int fd=clients[i];
        if(fd==-1 || fd==from_fd) continue;
        ssize_t off=0;
        while(off<n){
            off+=write(fd,buf+off,n-off);
        }
    }
}

static void rt_handler(int signo, siginfo_t *si, void *ctx){
    (void)ctx;
    int fd=si->si_fd;
    if(fd==listen_fd){
        while(1){
            struct sockaddr_in addr;
            socklen_t addr_len=sizeof(addr);
            int cfd=accept(listen_fd,(struct sockaddr*)&addr,&addr_len);
            if(cfd==-1) break;
            arm_sigio_on_fd(cfd);
            add_client(cfd);
        }
    } else {
        char buf[BUF_SZ];
        ssize_t n=read(fd,buf,sizeof(buf));
        if(n>0){
            write(fd,buf,n);
            broadcast(fd,buf,n);
        } else {
            remove_client(fd);
        }
    }
}

static int make_listen_socket(uint16_t port){
    int fd=socket(AF_INET,SOCK_STREAM,0);
    if(fd==-1) return -1;
    int optval=1;
    setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&optval,sizeof(optval));
    struct sockaddr_in addr={0};
    addr.sin_family=AF_INET;
    addr.sin_addr.s_addr=INADDR_ANY;
    addr.sin_port=htons(port);
    if(bind(fd,(struct sockaddr*)&addr,sizeof(addr))==-1) return -1;
    if(listen(fd,MAX_CLIENTS)==-1) return -1;
    return fd;
}

int main(int argc, char **argv){
    if(argc!=2){
        fprintf(stderr,"Usage: %s <port>\n",argv[0]);
        return 1;
    }
    uint16_t port=atoi(argv[1]);
    struct sigaction sa={0};
    sa.sa_sigaction=rt_handler;
    sa.sa_flags=SA_SIGINFO|SA_RESTART;
    if(sigaction(RT_SIG,&sa,NULL)==-1){
        perror("sigaction");
        return 1;
    }
    listen_fd=make_listen_socket(port);
    if(listen_fd==-1){
        perror("make_listen_socket");
        return 1;
    }
    printf("Realtime-signal echo server on %u (PID %ld), signal=%d\n",port,(long)getpid(),RT_SIG);
    while(1) pause();
}

