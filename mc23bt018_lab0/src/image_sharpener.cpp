#include <iostream>
#include "libppm.h"
#include <cstdint>
#include <chrono>
using namespace std;

struct image_t *S1_smoothen(struct image_t *input_image)
{
    auto start_smooth = chrono::steady_clock::now();
	struct image_t *smooth_image = new struct image_t;
	int h = input_image->height;
	int w = input_image->width;
	smooth_image->height = h;
	smooth_image->width = w;

	smooth_image->image_pixels = new uint8_t **[h];

	for (int i = 0; i < h; i++)
	{
		smooth_image->image_pixels[i] = new uint8_t *[w];
		for (int j = 0; j < w; j++)
		{
			smooth_image->image_pixels[i][j] = new uint8_t[3];

			smooth_image->image_pixels[i][j][0] = 0;
			smooth_image->image_pixels[i][j][1] = 0;
			smooth_image->image_pixels[i][j][2] = 0;
		}
	}
	int ni, nj;
	for (int i = 0; i < h; i++)
	{
		for (int j = 0; j < w; j++)
		{
			for (int k = 0; k < 3; k++)
			{
				int sum = 0;
				for (int di = -1; di <= 1; di++)
				{
					for (int dj = -1; dj <= 1; dj++)
					{
						ni = di + i;
						nj = dj + j;
						if (ni >= 0 && ni < h && nj >= 0 && nj < w)
						{
							sum = sum + input_image->image_pixels[ni][nj][k];
						}
					}
				}
				smooth_image->image_pixels[i][j][k] = sum / 9;
			}
		}
	}
    auto end_smooth = chrono::steady_clock::now();
    chrono::duration<double,milli> diff = end_smooth-start_smooth ;
    double duration = diff.count() ;

    cout << "[S1] Start: " << start_smooth.time_since_epoch().count()
         << " | End: " << end_smooth.time_since_epoch().count()
         << " | Duration: " << diff.count() << " ms\n";
	// TODO
	// remember to allocate space for smoothened_image. See read_ppm_file() in libppm.c for some help.
	return smooth_image;
}

struct image_t *S2_find_details(struct image_t *input_image, struct image_t *smoothened_image)
{
	// TODO
    auto start_details = chrono::steady_clock::now();
	struct image_t *details = new struct image_t;
	int h = input_image->height;
	int w = input_image->width;
	details->height = h;
	details->width = w;

	details->image_pixels = new uint8_t **[h];

	for (int i = 0; i < h; i++)
	{
		details->image_pixels[i] = new uint8_t *[w];
		for (int j = 0; j < w; j++)
		{
			details->image_pixels[i][j] = new uint8_t[3];

			details->image_pixels[i][j][0] = 0;
			details->image_pixels[i][j][1] = 0;
			details->image_pixels[i][j][2] = 0;
		}
	}

	for (int i = 0; i < h; i++)
	{
		for (int j = 0; j < w; j++)
		{
			for (int k = 0; k < 3; k++)
			{
				if (input_image->image_pixels[i][j][k] - smoothened_image->image_pixels[i][j][k] <= 0)
				{
					details->image_pixels[i][j][k] = 0;
				}
				else
				{
					details->image_pixels[i][j][k] = input_image->image_pixels[i][j][k] - smoothened_image->image_pixels[i][j][k];
				}
			}
		}
	}
    auto end_details = chrono::steady_clock::now();
    chrono::duration<double,milli> diff = end_details-start_details;
    double duration = diff.count();
    cout << "[S2] Start: " << start_details.time_since_epoch().count()
         << " | End: " << end_details.time_since_epoch().count()
         << " | Duration: " << diff.count() << " ms\n";
	return details;
}

struct image_t *S3_sharpen(struct image_t *input_image, struct image_t *details_image)
{
    
    auto start_sharpen = chrono::steady_clock::now();
	struct image_t *sharpen = new struct image_t;
	int h = input_image->height;
	int w = input_image->width;
	sharpen->height = h;
	sharpen->width = w;

	sharpen->image_pixels = new uint8_t **[h];

	for (int i = 0; i < h; i++)
	{
		sharpen->image_pixels[i] = new uint8_t *[w];
		for (int j = 0; j < w; j++)
		{
			sharpen->image_pixels[i][j] = new uint8_t[3];

			sharpen->image_pixels[i][j][0] = 0;
			sharpen->image_pixels[i][j][1] = 0;
			sharpen->image_pixels[i][j][2] = 0;
		}
	}

	for (int i = 0; i < h; i++)
	{
		for (int j = 0; j < w; j++)
		{
			for (int k = 0; k < 3; k++)
			{
				if (input_image->image_pixels[i][j][k] + details_image->image_pixels[i][j][k] >= 255)
				{
					sharpen->image_pixels[i][j][k] = 255;
				}
				else
				{
					sharpen->image_pixels[i][j][k] = input_image->image_pixels[i][j][k] + 1* details_image->image_pixels[i][j][k];
				}
			}
		}
	}
    auto end_sharpen = chrono::steady_clock::now();
    chrono::duration<double,milli> diff = end_sharpen-start_sharpen ;
    double duration = diff.count() ;
    cout << "[S3] Start: " << start_sharpen.time_since_epoch().count()
         << " | End: " << end_sharpen.time_since_epoch().count()
         << " | Duration: " << diff.count() << " ms\n";

	return sharpen;
}

int main(int argc, char **argv)
{
	if (argc != 3)
	{
		cout << "usage: ./a.out <path-to-original-image> <path-to-transformed-image>\n\n";
		exit(0);
	}

	struct image_t *input_image = read_ppm_file(argv[1]);

	struct image_t *smoothened_image = S1_smoothen(input_image);

	struct image_t *details_image = S2_find_details(input_image, smoothened_image);

	struct image_t *sharpened_image = S3_sharpen(input_image, details_image);

	write_ppm_file(argv[2], sharpened_image);

	return 0;
}