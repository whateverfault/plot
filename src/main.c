#include <stdio.h>

#define PLOT_IMPLEMENTATION
#include "plot.h"

FuncResult sin_func(double x){
    double sin_x = sin(x);
    
    return (FuncResult){
      .ok = true,
      .value = sin_x,
    };
}

FuncResult hyp_func(double x){
    if (x == 0) {
        return result_not_ok;
    }

    return (FuncResult){
            .ok = true,
            .value = 1.0 / x,
    };
}

FuncResult parabola_func(double x){
    return (FuncResult){
            .ok = true,
            .value = x*x,
    };
}

int main(void) {
    char *filename = "plot.png";
    
    double from = -M_PI * 2;
    double to = M_PI * 2;
    double zoom = 0.5;
    
    if (!plot_function_to_png(filename, sin_func, from, to, zoom)){
        return 1;
    }

    printf("Generated %s\n", filename);
}
