#include "../common/utils.h"
#include "../common/ppm.h"
#include "../common/sharpen.h"
#include <iostream>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstdint>
#include <vector>

namespace {
    struct Header { int32_t run, y0, y1; };

    bool recv_all(int fd, void* p, size_t n) {
        char* b = static_cast<char*>(p);
        size_t got = 0;
        while (got < n) {
            ssize_t m = recv(fd, b + got, n - got, 0);
            if (m <= 0) return false;
            got += static_cast<size_t>(m);
        }
        return true;
    }
    inline unsigned char sat8(int v) {
        return static_cast<unsigned char>(v < 0 ? 0 : (v > 255 ? 255 : v));
    }
    void s3_blk(const PPMImage& org, const DetailImage& det, int y0, int y1, PPMImage& out) {
        if (out.width != org.width || out.height != org.height)
            out = PPMImage(org.width, org.height, org.max_val);
        for (int r=y0; r<y1; ++r) {
            for (int c=0; c<org.width; ++c) {
                const Pixel& o = org.at(r,c);
                const DetailPixel& d = det.at(r,c);
                out.at(r,c) = {
                    sat8(static_cast<int>(o.r) + d.r),
                    sat8(static_cast<int>(o.g) + d.g),
                    sat8(static_cast<int>(o.b) + d.b)
                };
            }
        }
    }
} // namespace

int main(int argc, char* argv[]) {
    const int TH = 32;
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <server_ip> <port>\n";
        return 1;
    }
    const char* ip = argv[1];
    int port = std::stoi(argv[2]);

    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) { perror("socket"); return 1; }

    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(port);
    if (inet_pton(AF_INET, ip, &a.sin_addr) <= 0) { std::cerr<<"Invalid IP address.\n"; close(s); return 1; }
    if (connect(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) < 0) { perror("connect"); close(s); return 1; }

    std::cout << "Part 3.1 B: Connected to " << ip << ":" << port << "\n";

    int w=0, h=0, mv=255;
    if (!recv_all(s, &w, sizeof(int)) ||
        !recv_all(s, &h, sizeof(int)) ||
        !recv_all(s, &mv, sizeof(int))) {
        std::cerr << "Failed to receive image metadata.\n";
        close(s); return 1;
    }
    if (w<=0 || h<=0) { std::cerr<<"Invalid image dimensions received.\n"; close(s); return 1; }

    PPMImage org(w,h,mv), out(w,h,mv);
    DetailImage det(w,h);
    if (!recv_all(s, org.data.data(), org.data.size()*sizeof(Pixel))) {
        std::cerr << "Failed to receive original image data.\n";
        close(s); return 1;
    }

    std::vector<DetailPixel> slab(static_cast<size_t>(w) * TH);
    bool received_any = false;

    {   Timer timer("Part3.1_B_Tiled");
        while (true) {
            Header hdr{};
            ssize_t t = recv(s, &hdr, sizeof(hdr), MSG_WAITALL);
            if (t == 0) break;
            if (t < 0) { perror("recv"); close(s); return 1; }

            if (hdr.y0 < 0 || hdr.y1 <= hdr.y0 || hdr.y1 > h) {
                std::cerr << "Invalid header received.\n";
                close(s); return 1;
            }

            const int rows = hdr.y1 - hdr.y0;
            const size_t need = static_cast<size_t>(rows) * static_cast<size_t>(w);
            if (slab.size() < need) slab.resize(need);

            if (!recv_all(s, slab.data(), need * sizeof(DetailPixel))) {
                std::cerr << "Failed to receive tile data.\n";
                close(s); return 1;
            }

            for (int r = hdr.y0; r < hdr.y1; ++r)
                for (int c = 0; c < w; ++c)
                    det.at(r, c) = slab[static_cast<size_t>(r - hdr.y0) * static_cast<size_t>(w) + static_cast<size_t>(c)];

            s3_blk(org, det, hdr.y0, hdr.y1, out);
            received_any = true;
        }
    }

    close(s);
    if (!received_any) { std::cerr<<"No tile data received. Check server and port.\n"; return 1; }
    if (!writePPM("output_part3_1.ppm", out)) return 1;

    std::cout << "Part 3.1 B: Wrote output_part3_1.ppm successfully.\n";
    return 0;
}
