#include "../common/utils.h"
#include "../common/ppm.h"
#include "../common/sharpen.h"
#include <iostream>
#include <atomic>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/wait.h>
#include <unistd.h>
#include <new>
#include <algorithm>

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

// Progress counters shared between the three processes (number of tiles completed so far).
// a: tiles produced by S1 (A), b: tiles produced by S2 (B), c: tiles consumed by S3 (parent).
struct Seq { std::atomic<long> a; std::atomic<long> b; std::atomic<long> c; };

// Anonymous (IPC_PRIVATE) segment: inherited by the fork()ed children, no key collisions with
// stale segments, and marked for removal right away so it is freed even if a process crashes.
static void* shget(size_t n){int id=shmget(IPC_PRIVATE,n,IPC_CREAT|0600); if(id==-1){perror("shmget");_exit(1);} void* p=shmat(id,NULL,0); if(p==(void*)-1){perror("shmat");_exit(1);} shmctl(id,IPC_RMID,NULL); return p;}

static inline void spin_until(const std::atomic<long>& v,long target){while(v.load(std::memory_order_acquire)<target){}}

int main(){
    const int RPT=1000, TH=32;
    PPMImage src; if(!readPPM("images/input.ppm",src)) return 1;
    const int W=src.width, H=src.height;
    const long NT=(H+TH-1)/TH; // tiles per iteration

    // NOTE: the pixel buffers themselves must live in shared memory. Placing a PPMImage /
    // DetailImage object in shm is not enough: their std::vector storage is allocated on the
    // creating process' private heap, so after fork() every process wrote to its own
    // copy-on-write copy and the parent sharpened with all-zero details (output == input).
    Pixel*       sh_sm=(Pixel*)      shget((size_t)W*H*sizeof(Pixel));
    DetailPixel* sh_dt=(DetailPixel*)shget((size_t)W*H*sizeof(DetailPixel));
    Seq* sq=(Seq*)shget(sizeof(Seq));
    new (sq) Seq{{0},{0},{0}};

    PPMImage out(W,H,src.max_val);

    {
        Timer T("Part2.2_ShMemAtomics_Tiles");
        pid_t pA=fork();
        if(pA==0){
            PPMImage sm(W,H,src.max_val); long s=0;
            for(int r=0;r<RPT;++r){for(int y=0;y<H;y+=TH){
                int y0=y,y1=std::min(y+TH,H); s1_blk(src,y0,y1,sm);
                ++s; spin_until(sq->b,s-NT);              // B has finished with this slot's previous contents
                std::copy(&sm.data[(size_t)y0*W],&sm.data[(size_t)y1*W],sh_sm+(size_t)y0*W);
                sq->a.store(s,std::memory_order_release);
            }}
            _exit(0);
        }

        pid_t pB=fork();
        if(pB==0){
            PPMImage sm(W,H,src.max_val); DetailImage dt(W,H); long s=0;
            for(int r=0;r<RPT;++r){for(int y=0;y<H;y+=TH){
                int y0=y,y1=std::min(y+TH,H); ++s;
                spin_until(sq->a,s);                     // S1 tile ready
                std::copy(sh_sm+(size_t)y0*W,sh_sm+(size_t)y1*W,&sm.data[(size_t)y0*W]);
                s2_blk(src,sm,y0,y1,dt);
                spin_until(sq->c,s-NT);                  // S3 has finished with this slot's previous contents
                std::copy(&dt.data[(size_t)y0*W],&dt.data[(size_t)y1*W],sh_dt+(size_t)y0*W);
                sq->b.store(s,std::memory_order_release);
            }}
            _exit(0);
        }

        DetailImage dt(W,H); long s=0;
        for(int r=0;r<RPT;++r){for(int y=0;y<H;y+=TH){
            int y0=y,y1=std::min(y+TH,H); ++s;
            spin_until(sq->b,s);                         // S2 tile ready
            std::copy(sh_dt+(size_t)y0*W,sh_dt+(size_t)y1*W,&dt.data[(size_t)y0*W]);
            sq->c.store(s,std::memory_order_release);
            s3_blk(src,dt,y0,y1,out);
        }}
        wait(NULL); wait(NULL);
    }

    if(!writePPM("output_part2_2.ppm",out)) return 1;

    shmdt(sh_sm); shmdt(sh_dt); shmdt(sq); // segments were already marked IPC_RMID in shget()
    return 0;
}
