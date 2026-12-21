#include "../common/utils.h"
#include "../common/ppm.h"
#include "../common/sharpen.h"
#include <iostream>
#include <thread>
#include <semaphore.h>
#include <vector>
#include <atomic>

static inline unsigned char s8(int v){return (unsigned char)(v<0?0:(v>255?255:v));}

static inline void s1_blk(const PPMImage& in,int y0,int y1,PPMImage& out){
    if(out.width!=in.width||out.height!=in.height) out=PPMImage(in.width,in.height,in.max_val);
    for(int r=y0;r<y1;++r){for(int c=0;c<in.width;++c){int sr=0,sg=0,sb=0,ct=0;for(int dr=-1;dr<=1;++dr){int rr=r+dr;if(rr<0||rr>=in.height)continue;for(int dc=-1;dc<=1;++dc){int cc=c+dc;if(cc<0||cc>=in.width)continue;const Pixel& px=in.at(rr,cc);sr+=px.r;sg+=px.g;sb+=px.b;++ct;}}out.at(r,c)={(unsigned char)(sr/ct),(unsigned char)(sg/ct),(unsigned char)(sb/ct)};}}
}
static inline void s2_blk(const PPMImage& org,const PPMImage& sm,int y0,int y1,DetailImage& det){
    if(det.width!=org.width||det.height!=org.height) det=DetailImage(org.width,org.height);
    for(int r=y0;r<y1;++r){for(int c=0;c<org.width;++c){const Pixel& o=org.at(r,c);const Pixel& s=sm.at(r,c);det.at(r,c)={(int)o.r-(int)s.r,(int)o.g-(int)s.g,(int)o.b-(int)s.b};}}
}
static inline void s3_blk(const PPMImage& org,const DetailImage& det,int y0,int y1,PPMImage& out){
    if(out.width!=org.width||out.height!=org.height) out=PPMImage(org.width,org.height,org.max_val);
    for(int r=y0;r<y1;++r){for(int c=0;c<org.width;++c){const Pixel& o=org.at(r,c);const DetailPixel& d=det.at(r,c);out.at(r,c)={s8((int)o.r+d.r),s8((int)o.g+d.g),s8((int)o.b+d.b)};}}
}

struct S12{int run,y0,y1; std::vector<Pixel> slab;};
struct S23{int run,y0,y1; std::vector<DetailPixel> slab;};

int main(){
    const int RPT=1000, TH=32, CAP=4;
    std::string in_file="images/input.ppm"; PPMImage src; if(!readPPM(in_file,src)) return 1;
    PPMImage sm(src.width,src.height,src.max_val), out(src.width,src.height,src.max_val);
    DetailImage dt(src.width,src.height);
    // Private working buffers for A and C. Previously A wrote `sm` while B was also writing/reading
    // it, and C wrote `dt` while B was writing it: a data race (benign only because every
    // iteration produces identical values). Data now passes between threads only via q12 / q23.
    PPMImage smA(src.width,src.height,src.max_val);
    DetailImage dtC(src.width,src.height);

    std::vector<S12> q12(CAP); for(auto& e:q12){e.slab.resize((size_t)src.width*TH);}
    std::vector<S23> q23(CAP); for(auto& e:q23){e.slab.resize((size_t)src.width*TH);}

    sem_t e12,f12,e23,f23; sem_init(&e12,0,CAP); sem_init(&f12,0,0); sem_init(&e23,0,CAP); sem_init(&f23,0,0);
    std::atomic<int> t12{0},h12{0},t23{0},h23{0};

    auto A=[&](){
        for(int r=0;r<RPT;++r){for(int y=0;y<src.height;y+=TH){
            int y0=y,y1=std::min(y+TH,src.height); s1_blk(src,y0,y1,smA);
            sem_wait(&e12); int i=t12.load()%CAP; q12[i].run=r; q12[i].y0=y0; q12[i].y1=y1;
            for(int rr=y0;rr<y1;++rr){for(int x=0;x<src.width;++x){q12[i].slab[(size_t)(rr-y0)*src.width+x]=smA.at(rr,x);}}
            t12.fetch_add(1); sem_post(&f12);
        }}
    };
    auto B=[&](){
        for(int r=0;r<RPT;++r){for(int y=0;y<src.height;y+=TH){
            sem_wait(&f12); sem_wait(&e23); int i=h12.load()%CAP; int j=t23.load()%CAP;
            int y0=q12[i].y0, y1=q12[i].y1;
            for(int rr=y0;rr<y1;++rr){for(int x=0;x<src.width;++x){sm.at(rr,x)=q12[i].slab[(size_t)(rr-y0)*src.width+x];}}
            s2_blk(src,sm,y0,y1,dt); q23[j].run=q12[i].run; q23[j].y0=y0; q23[j].y1=y1;
            for(int rr=y0;rr<y1;++rr){for(int x=0;x<src.width;++x){q23[j].slab[(size_t)(rr-y0)*src.width+x]=dt.at(rr,x);}}
            h12.fetch_add(1); t23.fetch_add(1); sem_post(&e12); sem_post(&f23);
        }}
    };
    auto C=[&](){
        for(int r=0;r<RPT;++r){for(int y=0;y<src.height;y+=TH){
            sem_wait(&f23); int j=h23.load()%CAP; int y0=q23[j].y0, y1=q23[j].y1;
            for(int rr=y0;rr<y1;++rr){for(int x=0;x<src.width;++x){dtC.at(rr,x)=q23[j].slab[(size_t)(rr-y0)*src.width+x];}}
            s3_blk(src,dtC,y0,y1,out); h23.fetch_add(1); sem_post(&e23);
        }}
    };

    {
        Timer T("Part2.3_ThreadsSem_Tiles");
        std::thread a(A), b(B), c(C); a.join(); b.join(); c.join();
    }

    if(!writePPM("output_part2_3.ppm",out)) return 1;
    sem_destroy(&e12); sem_destroy(&f12); sem_destroy(&e23); sem_destroy(&f23);
    return 0;
}
