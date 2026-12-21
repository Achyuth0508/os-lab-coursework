#include "../common/utils.h"
#include "../common/ppm.h"
#include "../common/sharpen.h"
#include <iostream>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstdint>
#include <vector>

static bool recv_all(int fd,void* p,size_t n){
    char* b=(char*)p; size_t k=0;
    while(k<n){ ssize_t m=recv(fd,b+k,n-k,0); if(m<=0) return false; k+=m; }
    return true;
}
static inline unsigned char sat8(int v){ return (unsigned char)(v<0?0:(v>255?255:v)); }

static void s2_blk(const PPMImage& org,const PPMImage& sm,int y0,int y1,DetailImage& det){
    if(det.width!=org.width||det.height!=org.height) det=DetailImage(org.width,org.height);
    for(int r=y0;r<y1;++r)
        for(int c=0;c<org.width;++c){
            const Pixel& o=org.at(r,c); const Pixel& s=sm.at(r,c);
            det.at(r,c)={(int)o.r-(int)s.r,(int)o.g-(int)s.g,(int)o.b-(int)s.b};
        }
}
static void s3_blk(const PPMImage& org,const DetailImage& det,int y0,int y1,PPMImage& out){
    if(out.width!=org.width||out.height!=org.height) out=PPMImage(org.width,org.height,org.max_val);
    for(int r=y0;r<y1;++r)
        for(int c=0;c<org.width;++c){
            const Pixel& o=org.at(r,c); const DetailPixel& d=det.at(r,c);
            out.at(r,c)={sat8((int)o.r+d.r),sat8((int)o.g+d.g),sat8((int)o.b+d.b)};
        }
}

static uint32_t fnv1a(const void* p,size_t n){
    const uint8_t* s=(const uint8_t*)p; uint32_t h=2166136261u;
    for(size_t i=0;i<n;++i){ h^=s[i]; h*=16777619u; }
    return h;
}

struct TileHdr{uint32_t magic;int32_t run;int32_t y0;int32_t y1;uint32_t nbytes;uint32_t checksum;};

int main(int argc,char* argv[]){
    const int TH=32; const uint32_t MAGIC=0x54494C45u;
    if(argc!=3){ std::cerr<<"Usage: "<<argv[0]<<" <server_ip> <port>\n"; return 1; }
    const char* ip=argv[1]; int port=std::stoi(argv[2]);

    int s=socket(AF_INET,SOCK_STREAM,0); if(s<0){ perror("socket"); return 1; }
    sockaddr_in a{}; a.sin_family=AF_INET; a.sin_port=htons(port);
    if(inet_pton(AF_INET,ip,&a.sin_addr)<=0){ std::cerr<<"bad ip\n"; close(s); return 1; }
    if(connect(s,(sockaddr*)&a,sizeof(a))<0){ perror("connect"); close(s); return 1; }
    std::cout<<"Part 3.2 B: Connected.\n";

    int w=0,h=0,mv=255;
    if(!recv_all(s,&w,sizeof(int)))  { close(s); return 1; }
    if(!recv_all(s,&h,sizeof(int)))  { close(s); return 1; }
    if(!recv_all(s,&mv,sizeof(int))) { close(s); return 1; }
    if(w<=0||h<=0){ std::cerr<<"bad dims\n"; close(s); return 1; }

    PPMImage org(w,h,mv), sm(w,h,mv), out(w,h,mv);
    DetailImage det(w,h);
    if(!recv_all(s,org.data.data(),org.data.size()*sizeof(Pixel))){ close(s); return 1; }

    std::vector<Pixel> slab((size_t)w*TH);
    int32_t last_run=-1; int last_y=-1; bool any=false;

    {   Timer T("Part3.2_B_Tiled");
        for(;;){
            TileHdr hpk{};
            ssize_t t=recv(s,&hpk,sizeof(hpk),MSG_WAITALL);
            if(t==0){ break; }
            if(t<0){ perror("recv"); close(s); return 1; }

            if(hpk.magic!=MAGIC){ std::cerr<<"bad magic\n"; close(s); return 1; }
            if(hpk.y0<0||hpk.y1<=hpk.y0||hpk.y1>h){ std::cerr<<"bad range\n"; close(s); return 1; }
            if(hpk.nbytes!=(uint32_t)((size_t)(hpk.y1-hpk.y0)*w*sizeof(Pixel))){ std::cerr<<"bad nbytes\n"; close(s); return 1; }

            size_t need_px=(size_t)(hpk.y1-hpk.y0)*w;
            if(slab.size()<need_px) slab.resize(need_px);
            if(!recv_all(s,slab.data(),hpk.nbytes)){ close(s); return 1; }

            uint32_t chk=fnv1a(slab.data(),hpk.nbytes);
            if(chk!=hpk.checksum){ std::cerr<<"checksum mismatch\n"; close(s); return 1; }

            if(hpk.run<last_run || (hpk.run==last_run && hpk.y0<=last_y)){
                std::cerr<<"order error\n"; close(s); return 1;
            }
            last_run=hpk.run; last_y=hpk.y0;

            for(int rr=hpk.y0; rr<hpk.y1; ++rr)
                for(int x=0; x<w; ++x)
                    sm.at(rr,x)=slab[(size_t)(rr-hpk.y0)*w + x];

            s2_blk(org,sm,hpk.y0,hpk.y1,det);
            s3_blk(org,det,hpk.y0,hpk.y1,out);
            any=true;
        }
    }

    close(s);
    if(!any){ std::cerr<<"no tiles\n"; return 1; }
    if(!writePPM("output_part3_2.ppm",out)) return 1;
    std::cout<<"Part 3.2 B: Wrote output_part3_2.ppm\n";
    return 0;
}
