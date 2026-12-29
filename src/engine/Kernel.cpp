#include "Kernel.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace {

const double PI = 3.14159265358979323846;
// Edge pixels are split to SUB_PIXELS*SUB_PIXELS parts to get anti-aliasing and sub-pixel accuracy
const int SUB_PIXELS = 16;

// Part of the pixel (x, y) that is covered by the shape
template <class Shape>
double getCoverage(const Shape& shape, double x, double y) {
    int count = 0;
    for (int j = 0; j < SUB_PIXELS; j++) {
        for (int i = 0; i < SUB_PIXELS; i++) {
            if (shape.contains(x + (i + 0.5)/SUB_PIXELS - 0.5, y + (j + 0.5)/SUB_PIXELS - 0.5)) {
                count++;
            }
        }
    }
    return double(count)/(SUB_PIXELS*SUB_PIXELS);
}

struct Disc {
    double radius;
    bool contains(double x, double y) const {
        return x*x + y*y <= radius*radius;
    }
};

// Line 1 pixel wide, with ends extended by half of a pixel
struct Line {
    double halfLength, cosAngle, sinAngle;
    bool contains(double x, double y) const {
        double along = x*cosAngle + y*sinAngle;
        double across = y*cosAngle - x*sinAngle;
        return std::fabs(along) <= halfLength + 0.5 && std::fabs(across) <= 0.5;
    }
};

}

Kernel::Kernel(int halfSize) : size(2*halfSize + 1), values(size_t(size)*size, 0.0) {
}

double& Kernel::at(int x, int y) {
    return values[size_t(y)*size + x];
}

double Kernel::at(int x, int y) const {
    return values[size_t(y)*size + x];
}

void Kernel::normalize() {
    double sum = 0;
    for (size_t i = 0; i < values.size(); i++) {
        sum += values[i];
    }
    if (sum <= 0) {
        std::fill(values.begin(), values.end(), 0.0);
        at(size/2, size/2) = 1;
        return;
    }
    for (size_t i = 0; i < values.size(); i++) {
        values[i] /= sum;
    }
}

Kernel buildFocusKernel(double radius, double edgeFeather, double correctionStrength) {
    const int half = int(std::ceil(radius)) + 1;
    const double strength = correctionStrength/100;
    const double sigma = std::max(radius*edgeFeather/100, 1e-6);
    const Disc disc = { radius };

    Kernel kernel(half);
    for (int y = -half; y <= half; y++) {
        for (int x = -half; x <= half; x++) {
            double dist = std::sqrt(double(x)*x + double(y)*y);
            double value;
            if (dist <= radius - 1) {
                value = 1;
            } else if (dist >= radius + 1) {
                value = 0;
            } else {
                value = getCoverage(disc, x, y);
            }

            // Edge correction
            if (dist <= radius) {
                if (strength > 0) {
                    value *= 1 - strength;
                }
                double distToEdge = (dist - radius)/sigma;
                value += strength*std::exp(-distToEdge*distToEdge/2);
            }
            kernel.at(x + half, y + half) = std::min(std::max(value, 0.0), 1.0);
        }
    }
    kernel.normalize();
    return kernel;
}

Kernel buildMotionKernel(double halfLength, double angleInDegrees) {
    const int half = int(std::ceil(halfLength)) + 2;
    const double angle = PI*angleInDegrees/180;
    const Line line = { halfLength, std::cos(angle), std::sin(angle) };

    Kernel kernel(half);
    for (int y = -half; y <= half; y++) {
        for (int x = -half; x <= half; x++) {
            // Pixels far from the line are always empty
            if (std::fabs(y*line.cosAngle - x*line.sinAngle) < 1.5) {
                kernel.at(x + half, y + half) = getCoverage(line, x, y);
            }
        }
    }
    kernel.normalize();
    return kernel;
}

Kernel buildGaussianKernel(double sigma) {
    // 3 sigmas to each side, so that kernel tails are not cut off
    const int half = int(std::ceil(3*sigma)) + 1;

    Kernel kernel(half);
    for (int y = -half; y <= half; y++) {
        for (int x = -half; x <= half; x++) {
            kernel.at(x + half, y + half) = std::exp(-(double(x)*x + double(y)*y)/(2*sigma*sigma));
        }
    }
    kernel.normalize();
    return kernel;
}
