extern "C" {
#include "stdio.h"
#include "unistd.h"
}

// Simple complex number class to demonstrate C++ features
class Complex {
public:
    float r, i;
    Complex(float real, float imag) : r(real), i(imag) {}
    
    Complex operator+(const Complex& other) const {
        return Complex(r + other.r, i + other.i);
    }
    
    Complex operator*(const Complex& other) const {
        return Complex(r * other.r - i * other.i, r * other.i + i * other.r);
    }
    
    float magnitude_sq() const {
        return r * r + i * i;
    }
};

extern "C" int main() {
    printf("=== C++ Mandelbrot Fractal ===\n");
    
    const int width = 60;
    const int height = 24;
    const int max_iter = 30;
    
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            float cx = (x - width / 2.0f) * 4.0f / width;
            float cy = (y - height / 2.0f) * 4.0f / width;
            
            Complex c(cx, cy);
            Complex z(0, 0);
            
            int iter = 0;
            while (iter < max_iter && z.magnitude_sq() < 4.0f) {
                z = z * z + c;
                iter++;
            }
            
            if (iter == max_iter) {
                printf("#");
            } else if (iter > 10) {
                printf("*");
            } else if (iter > 5) {
                printf(".");
            } else {
                printf(" ");
            }
        }
        printf("\n");
    }
    
    printf("\nGenerated using C++ Classes & Operator Overloading!\n");
    _exit(0);
    return 0;
}
