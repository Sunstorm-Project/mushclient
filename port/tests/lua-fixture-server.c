/* Credential-free test peer: guest loopback only; stdout records client bytes. */
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <stdio.h>
int main(void){
    int listener=socket(AF_INET,SOCK_STREAM,0),yes=1;
    struct sockaddr_in address;
    if(listener<0)return 1;
    setsockopt(listener,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof yes);
    memset(&address,0,sizeof address);address.sin_family=AF_INET;
    address.sin_port=htons(4057);address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(bind(listener,(struct sockaddr*)&address,sizeof address)||listen(listener,1))return 2;
    alarm(180);
    int peer=accept(listener,0,0);if(peer<0)return 3;
    const char text[]="Original Lua lifecycle fixture - Solaris 7 SPARC\r\n"
        "Normal: \033[31mred \033[32mgreen \033[34mblue\033[0m\r\nPending prompt> ";
    for(unsigned i=0;i<sizeof text-1;++i)if(write(peer,text+i,1)!=1)return 4;
    char buffer[512];ssize_t count;
    while((count=read(peer,buffer,sizeof buffer))>0){fwrite(buffer,1,count,stdout);fflush(stdout);}
    close(peer);close(listener);return 0;
}
