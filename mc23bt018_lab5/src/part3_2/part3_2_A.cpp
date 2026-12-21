#include "../common/utils.h"
#include "../common/ppm.h"
#include "../common/sharpen.h"
#include <iostream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <cstdint>
#include <vector>

static bool send_all(int fd,const void* p,size_t n){
    const char* b=(const char*)p; size_t k=0;
    while(k<n){ ssize_t m=send(fd,b+k,n-k,MSG_NOSIGNAL); if(m<=0) return false; k+=m; }
    return true;
}

static uint32_t fnv1a(const void* p,size_t n){
    const uint8_t* s=(const uint8_t*)p; uint32_t h=2166136261u;
    for(size_t i=0;i<n;++i){ h^=s[i]; h*=16777619u; }
    return h;
}

static void s1_blk(const PPMImage& in,int y0,int y1,PPMImage& out){
    if(out.width!=in.width||out.height!=in.height) out=PPMImage(in.width,in.height,in.max_val);
    for(int r=y0;r<y1;++r){
        for(int c=0;c<in.width;++c){
            int sr=0,sg=0,sb=0,ct=0;
            for(int dr=-1;dr<=1;++dr){
                int rr=r+dr; if(rr<0||rr>=in.height) continue;
                for(int dc=-1;dc<=1;++dc){
                    int cc=c+dc; if(cc<0||cc>=in.width) continue;
                    const Pixel& px=in.at(rr,cc);
                    sr+=px.r; sg+=px.g; sb+=px.b; ++ct;
                }
            }
            out.at(r,c)={(unsigned char)(sr/ct),(unsigned char)(sg/ct),(unsigned char)(sb/ct)};
        }
    }
}

struct TileHdr{uint32_t magic;int32_t run;int32_t y0;int32_t y1;uint32_t nbytes;uint32_t checksum;};

int main(int argc,char* argv[]){
    const int LOOPS=1000, TH=32; const uint32_t MAGIC=0x54494C45u;
    if(argc!=3){ std::cerr<<"Usage: "<<argv[0]<<" <bind_ip> <port>\n"; return 1; }
    const char* bind_ip=argv[1]; int port=std::stoi(argv[2]);

    PPMImage src; if(!readPPM("images/input.ppm",src)) return 1;
    PPMImage sm(src.width,src.height,src.max_val);

    int s=socket(AF_INET,SOCK_STREAM,0); if(s<0){ perror("socket"); return 1; }
    // Option names are not bit flags (SO_REUSEADDR|SO_REUSEPORT == SO_REUSEPORT on Linux); see part3_1_A.cpp.
    int opt=1; if(setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&opt,sizeof(opt))<0) perror("setsockopt(SO_REUSEADDR)");

    sockaddr_in a{}; a.sin_family=AF_INET; a.sin_port=htons(port);
    if(inet_pton(AF_INET,bind_ip,&a.sin_addr)<=0){ std::cerr<<"Invalid bind IP\n"; close(s); return 1; }
    if(bind(s,(sockaddr*)&a,sizeof(a))<0){ perror("bind"); close(s); return 1; }
    if(listen(s,1)<0){ perror("listen"); close(s); return 1; }
    std::cout<<"Part 3.2 A: Listening on "<<bind_ip<<":"<<port<<"\n";

    socklen_t alen=sizeof(a);
    int c=accept(s,(sockaddr*)&a,&alen);
    if(c<0){ perror("accept"); close(s); return 1; }
    std::cout<<"Part 3.2 A: Client connected.\n";

    if(!send_all(c,&src.width,sizeof(int)))  return 1;
    if(!send_all(c,&src.height,sizeof(int))) return 1;
    if(!send_all(c,&src.max_val,sizeof(int)))return 1;
    if(!send_all(c,src.data.data(),src.data.size()*sizeof(Pixel))) return 1;

    std::vector<Pixel> slab((size_t)src.width*TH);

    {   Timer T("Part3.2_A_Tiled");
        for(int r=0;r<LOOPS;++r){
            for(int y=0;y<src.height;y+=TH){
                int y0=y, y1=std::min(y+TH,src.height);
                s1_blk(src,y0,y1,sm);
                for(int rr=y0;rr<y1;++rr)
                    for(int x=0;x<src.width;++x)
                        slab[(size_t)(rr-y0)*src.width+x]=sm.at(rr,x);

                TileHdr h{}; h.magic=MAGIC; h.run=r; h.y0=y0; h.y1=y1;
                h.nbytes=(uint32_t)((size_t)(y1-y0)*src.width*sizeof(Pixel));
                h.checksum=fnv1a(slab.data(),h.nbytes);

                if(!send_all(c,&h,sizeof(h))) break;
                if(!send_all(c,slab.data(),h.nbytes)) break;
            }
        }
    }

    close(c); close(s);
    std::cout<<"Part 3.2 A: Completed.\n";
    return 0;
}
