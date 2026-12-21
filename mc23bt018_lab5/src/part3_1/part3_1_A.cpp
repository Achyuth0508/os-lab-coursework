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

namespace {
    struct Header { int32_t run, y0, y1; };

    bool send_all(int fd, const void* p, size_t n) {
        const char* b = static_cast<const char*>(p);
        size_t k = 0;
        while (k < n) {
            ssize_t m = send(fd, b + k, n - k, MSG_NOSIGNAL);
            if (m <= 0) return false;
            k += static_cast<size_t>(m);
        }
        return true;
    }
    inline unsigned char sat8(int v) {
        return static_cast<unsigned char>(v < 0 ? 0 : (v > 255 ? 255 : v));
    }
    void s1_blk(const PPMImage& in, int y0, int y1, PPMImage& out) {
        if (out.width != in.width || out.height != in.height)
            out = PPMImage(in.width, in.height, in.max_val);
        for (int r = y0; r < y1; ++r) {
            for (int c = 0; c < in.width; ++c) {
                int sr=0, sg=0, sb=0, ct=0;
                for (int dr=-1; dr<=1; ++dr) {
                    int rr=r+dr; if (rr<0 || rr>=in.height) continue;
                    for (int dc=-1; dc<=1; ++dc) {
                        int cc=c+dc; if (cc<0 || cc>=in.width) continue;
                        const Pixel& px = in.at(rr,cc);
                        sr+=px.r; sg+=px.g; sb+=px.b; ++ct;
                    }
                }
                out.at(r,c) = {
                    static_cast<unsigned char>(sr/ct),
                    static_cast<unsigned char>(sg/ct),
                    static_cast<unsigned char>(sb/ct)
                };
            }
        }
    }
    void s2_blk(const PPMImage& org, const PPMImage& sm, int y0, int y1, DetailImage& det) {
        if (det.width != org.width || det.height != org.height)
            det = DetailImage(org.width, org.height);
        for (int r=y0; r<y1; ++r) {
            for (int c=0; c<org.width; ++c) {
                const Pixel& o = org.at(r,c);
                const Pixel& s = sm.at(r,c);
                det.at(r,c) = { int(o.r)-int(s.r), int(o.g)-int(s.g), int(o.b)-int(s.b) };
            }
        }
    }
} // namespace

int main(int argc, char* argv[]) {
    const int LOOP_CYCLES = 1000, TH = 32;

    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <bind_ip> <port>\n";
        return 1;
    }
    const char* bind_ip = argv[1];
    int port = std::stoi(argv[2]);

    PPMImage src;
    if (!readPPM("images/input.ppm", src)) return 1;
    PPMImage sm(src.width, src.height, src.max_val);
    DetailImage dt(src.width, src.height);

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) { perror("socket"); return 1; }
    // Socket option names are not bit flags: SO_REUSEADDR|SO_REUSEPORT (2|15 on Linux) silently set
    // only SO_REUSEPORT, which also lets a second server bind the same port. SO_REUSEADDR is what
    // allows a quick restart while the old connection is in TIME_WAIT.
    int opt=1; if (setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) perror("setsockopt(SO_REUSEADDR)");

    sockaddr_in addr{}; addr.sin_family=AF_INET; addr.sin_port=htons(port);
    if (inet_pton(AF_INET, bind_ip, &addr.sin_addr) <= 0) { std::cerr<<"Invalid bind IP\n"; close(srv); return 1; }
    if (bind(srv, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) { perror("bind"); close(srv); return 1; }
    if (listen(srv, 1) < 0) { perror("listen"); close(srv); return 1; }
    std::cout << "Part 3.1 A (SERVER): Listening on " << bind_ip << ":" << port << "\n";

    sockaddr_in peer{}; socklen_t plen=sizeof(peer);
    int cli = accept(srv, reinterpret_cast<sockaddr*>(&peer), &plen);
    if (cli < 0) { perror("accept"); close(srv); return 1; }
    std::cout << "Part 3.1 A: Client connected.\n";

    if (!send_all(cli, &src.width,  sizeof(int)) ||
        !send_all(cli, &src.height, sizeof(int)) ||
        !send_all(cli, &src.max_val,sizeof(int)) ||
        !send_all(cli, src.data.data(), src.data.size()*sizeof(Pixel))) {
        std::cerr << "Send meta/image failed\n";
        close(cli); close(srv); return 1;
    }

    std::vector<DetailPixel> slab(static_cast<size_t>(src.width) * TH);

    {
        Timer T("Part3.1_A_Tiled");
        for (int run=0; run<LOOP_CYCLES; ++run) {
            for (int y=0; y<src.height; y+=TH) {
                const int y0 = y, y1 = std::min(y+TH, src.height);
                s1_blk(src, y0, y1, sm);
                s2_blk(src, sm, y0, y1, dt);

                for (int rr=y0; rr<y1; ++rr)
                    for (int x=0; x<src.width; ++x)
                        slab[static_cast<size_t>(rr-y0)*src.width + x] = dt.at(rr,x);

                const Header h{ run, y0, y1 };
                const size_t bytes = static_cast<size_t>(y1-y0)*src.width*sizeof(DetailPixel);
                if (!send_all(cli, &h, sizeof(h)) || !send_all(cli, slab.data(), bytes)) {
                    std::cerr << "send tile failed\n";
                    run = LOOP_CYCLES; break;
                }
            }
        }
    }

    close(cli);
    close(srv);
    std::cout << "Part 3.1 A: Completed.\n";
    return 0;
}
