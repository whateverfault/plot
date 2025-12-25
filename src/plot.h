#ifndef PLOT_PLOT_H
#define PLOT_PLOT_H

#include <stdbool.h>

typedef struct {
    bool ok;
    double value;
} FuncResult;

typedef FuncResult (*func_t)(double x);

bool plot_function_to_png(char *filename, func_t func, double from_d, double to_d, double zoom);

const FuncResult result_not_ok = {
        .ok = false,
};

#ifdef PLOT_IMPLEMENTATION

#include <math.h>
#include <float.h>
#include <stdint.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

#define PLOT_BASE_COLOR 0xFFFFFF
#define PLOT_COLOR 0xFF0000

#define MIN_WIDTH 500
#define MAX_WIDTH (MIN_WIDTH * 1000)

#define MAX(x, y) ((x) > (y) ? (x) : (y))
#define MIN(x, y) ((x) > (y) ? (y) : (x))
#define ABS(x) ((x) >= 0 ? (x) : -(x))

#define ARR_AT(xs, x, y) (xs).items[((y) * (xs).width) + (x)]

typedef struct{
    uint32_t *items;
    int width;
    int height;
} PlotPixels;

typedef struct{
    double min;
    double max;
} PlotRange;

typedef struct{
    PlotPixels pixels;
    func_t func;

    PlotRange range_x;
    PlotRange range_y;
    
    int half_width;
    int half_height;
} Plot;

static uint32_t get_color(uint32_t base){
    return 0x000000FF | (base << 8);
}

static void set_min_max_y(Plot *plot){
    double min = INFINITY;
    double max = -INFINITY;

    int samples = 5000;
    double step = (plot->range_x.max - plot->range_x.min) / samples;

    for (int i = 0; i <= samples; ++i) {
        double x = plot->range_x.min + i * step;
        FuncResult result = plot->func(x);
        if (!result.ok) continue;

        min = MIN(min, result.value);
        max = MAX(max, result.value);
    }
    
    if (min == max) {
        min -= 1.0;
        max += 1.0;
    }

    plot->range_y.min = min;
    plot->range_y.max = max;
}


static int map_x(const Plot *plot, double x) {
    double t = (x - plot->range_x.min) / (plot->range_x.max - plot->range_x.min);
    return (int)(t * (plot->pixels.width - 1));
}

static int map_y(const Plot *plot, double y) {
    double t = (y - plot->range_y.min) / (plot->range_y.max - plot->range_y.min);
    return (int)((1.0 - t) * (plot->pixels.height - 1));
}

static void draw_line(PlotPixels pixels, int x0, int y0, int x1, int y1, uint32_t color) {
    int dx = ABS(x1 - x0);
    int dy = ABS(y1 - y0);

    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;

    int err = dx - dy;

    while (true) {
        if (x0 >= 0 && x0 < pixels.width
            &&  y0 >= 0 && y0 < pixels.height) {
            ARR_AT(pixels, x0, y0) = color;
        }

        if (x0 == x1 && y0 == y1){
            break;
        }

        int e2 = 2 * err;

        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }

        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
    }
}

static void plot_points(Plot plot, double eps){
    int prev_x = -1;
    int prev_y = -1;

    for (double x = plot.range_x.min; x <= plot.range_x.max; x += eps) {
        FuncResult result = plot.func(x);
        if (!result.ok) {
            prev_x = -1;
            continue;
        }

        int px = map_x(&plot, x);
        int py = map_y(&plot, result.value);

        if (px < 0 || px >= plot.pixels.width 
        ||  py < 0 || py >= plot.pixels.height) {
            prev_x = -1;
            continue;
        }

        if (prev_x >= 0) {
            draw_line(plot.pixels,prev_x, prev_y,px, py,get_color(PLOT_COLOR));
        } else {
            ARR_AT(plot.pixels, px, py) = get_color(PLOT_COLOR);
        }

        prev_x = px;
        prev_y = py;
    }
}

static void plot_base(Plot plot){
    if (plot.range_x.min <= 0 && plot.range_x.max >= 0) {
        double x0 = map_x(&plot, 0);
        for (size_t y = 0; y < plot.pixels.height; ++y) {
            ARR_AT(plot.pixels, (int) x0, y) = get_color(PLOT_BASE_COLOR);
        }
    }

    if (plot.range_y.min <= 0 && plot.range_y.max >= 0) {
        double y0 = map_y(&plot, 0);
        for (size_t x = 0; x < plot.pixels.width; ++x) {
            ARR_AT(plot.pixels, x, (int) y0) = get_color(PLOT_BASE_COLOR);
        }
    }
}

bool plot_function_to_png(char *filename, func_t func, double from_d, double to_d, double zoom){
    zoom = 1 / zoom;
    
    const double plot_ratio = 800.0 / 600.0;

    double range_x = ABS(to_d - from_d);

    int width = (int)range_x;
    width = MAX(width, MIN_WIDTH);
    width = MIN(width, MAX_WIDTH);
    
    int height = (int)(width / plot_ratio);

    uint32_t *pixels = (uint32_t*)malloc(width * height * sizeof(uint32_t));
    if (pixels == NULL) {
        fprintf(stderr, "Couldn't allocate enough memory.");
        return false;
    }

    Plot plot = {
            .pixels = {
                    .items = pixels,
                    .width = width,
                    .height = height,
            },
            
            .func = func,
            
            .range_x = {
                    .min = from_d,
                    .max = to_d,
            },
            
            .half_width = width / 2,
            .half_height = height / 2,
    };

    double eps = (plot.range_x.max - plot.range_x.min) / plot.pixels.width;
    
    set_min_max_y(&plot);
    
    plot.range_y.min *= zoom;
    plot.range_y.max *= zoom;
    
    plot_base(plot);
    plot_points(plot, eps);

    if (!stbi_write_png(filename, width, height, 4, pixels, width * (int)sizeof(uint32_t))) {
        fprintf(stderr, "Couldn't save image '%s'.", filename);
        return false;
    }

    free(pixels);
    return true;
}

#endif // PLOT_IMPLEMENTATION

#endif //PLOT_PLOT_H
