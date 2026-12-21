#include "../common/utils.h"
#include "../common/ppm.h"
#include "../common/sharpen.h"
#include <iostream>
#include <unistd.h>
#include <sys/wait.h>
#include <cstdint>
#include <vector>

static inline void wrall(int fd,const void* p,size_t n){const char* b=(const char*)p;size_t k=0;while(k<n){ssize_t m=write(fd,b+k,n-k);if(m<=0){perror("write");_exit(1);}k+=m;}}
static inline void rdall(int fd,void* p,size_t n){char* b=(char*)p;size_t k=0;while(k<n){ssize_t m=read(fd,b+k,n-k);if(m<0){perror("read");_exit(1);}if(m==0){std::cerr<<"eof\n";_exit(1);}k+=m;}}
static inline unsigned char sat8(int v){return (unsigned char)(v<0?0:(v>255?255:v));}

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
    for(int r=y0;r<y1;++r){for(int c=0;c<org.width;++c){const Pixel& o=org.at(r,c);const DetailPixel& d=det.at(r,c);out.at(r,c)={sat8((int)o.r+d.r),sat8((int)o.g+d.g),sat8((int)o.b+d.b)};}}
}

int main(){
    const int RPT=1000;
    const int TH=32;
    std::string in_path="images/input.ppm";
    PPMImage src; if(!readPPM(in_path,src)) return 1;
    PPMImage sm(src.width,src.height,src.max_val);
    DetailImage dt(src.width,src.height);
    PPMImage out(src.width,src.height,src.max_val);

    int p12[2],p23[2]; if(pipe(p12)==-1||pipe(p23)==-1){perror("pipe");return 1;}
    struct H{int32_t run;int32_t y0;int32_t y1;};

    {
        Timer T("Part2.1_Pipes_Tiles");
        pid_t a=fork();
        if(a==0){
            close(p12[0]); close(p23[0]); close(p23[1]);
            std::vector<Pixel> slab; slab.resize((size_t)src.width*TH);
            for(int r=0;r<RPT;++r){
                for(int y=0;y<src.height;y+=TH){
                    int y0=y, y1=std::min(y+TH,src.height);
                    s1_blk(src,y0,y1,sm);
                    for(int rr=y0;rr<y1;++rr){for(int x=0;x<src.width;++x){slab[(size_t)(rr-y0)*src.width+x]=sm.at(rr,x);}}
                    H h{r,y0,y1};
                    wrall(p12[1],&h,sizeof(h));
                    wrall(p12[1],slab.data(),(size_t)(y1-y0)*src.width*sizeof(Pixel));
                }
            }
            close(p12[1]); _exit(0);
        }

        pid_t b=fork();
        if(b==0){
            close(p12[1]); close(p23[0]);
            std::vector<Pixel> slabS; slabS.resize((size_t)src.width*TH);
            std::vector<DetailPixel> slabD; slabD.resize((size_t)src.width*TH);
            for(;;){
                H h; ssize_t t=read(p12[0],&h,sizeof(h)); if(t==0) break; if(t<0){perror("read");_exit(1);}
                if((size_t)t<sizeof(h)) rdall(p12[0],((char*)&h)+t,sizeof(h)-t);
                int rows=h.y1-h.y0;
                rdall(p12[0],slabS.data(),(size_t)rows*src.width*sizeof(Pixel));
                for(int rr=h.y0;rr<h.y1;++rr){for(int x=0;x<src.width;++x){sm.at(rr,x)=slabS[(size_t)(rr-h.y0)*src.width+x];}}
                s2_blk(src,sm,h.y0,h.y1,dt);
                for(int rr=h.y0;rr<h.y1;++rr){for(int x=0;x<src.width;++x){slabD[(size_t)(rr-h.y0)*src.width+x]=dt.at(rr,x);}}
                wrall(p23[1],&h,sizeof(h));
                wrall(p23[1],slabD.data(),(size_t)rows*src.width*sizeof(DetailPixel));
            }
            close(p12[0]); close(p23[1]); _exit(0);
        }

        close(p12[0]); close(p12[1]); close(p23[1]);
        std::vector<DetailPixel> slabD; slabD.resize((size_t)src.width*TH);
        for(;;){
            H h; ssize_t t=read(p23[0],&h,sizeof(h)); if(t==0) break; if(t<0){perror("read");return 1;}
            if((size_t)t<sizeof(h)) rdall(p23[0],((char*)&h)+t,sizeof(h)-t);
            int rows=h.y1-h.y0;
            rdall(p23[0],slabD.data(),(size_t)rows*src.width*sizeof(DetailPixel));
            for(int rr=h.y0;rr<h.y1;++rr){for(int x=0;x<src.width;++x){dt.at(rr,x)=slabD[(size_t)(rr-h.y0)*src.width+x];}}
            s3_blk(src,dt,h.y0,h.y1,out);
        }
        close(p23[0]);
        wait(NULL); wait(NULL);
    }

    if(!writePPM("output_part2_1.ppm",out)) return 1;
    return 0;
}
