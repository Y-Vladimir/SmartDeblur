// Tests of the deconvolution engine. They don't need Qt or any test framework

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <string>
#include <vector>

#include "engine/Deconvolver.h"
#include "engine/LinearLight.h"

static int failuresCount = 0;

static void check(bool condition, const std::string& text) {
    std::printf("  %s %s\n", condition ? "ok  " : "FAIL", text.c_str());
    if (!condition) {
        failuresCount++;
    }
}

static void checkNear(double actual, double expected, double tolerance, const std::string& text) {
    char values[100];
    std::snprintf(values, sizeof(values), ": %.4f, expected %.4f +- %.4f", actual, expected, tolerance);
    check(std::fabs(actual - expected) <= tolerance, text + values);
}

static void checkAtLeast(double actual, double minimum, const std::string& text) {
    char values[100];
    std::snprintf(values, sizeof(values), ": %.2f, at least %.2f", actual, minimum);
    check(actual >= minimum, text + values);
}

typedef std::vector<double> Channel;

static const int WIDTH = 192;
static const int HEIGHT = 160;
static const double SMOOTH = 29; // default value of the slider

static double getSum(const Kernel& kernel) {
    double sum = 0;
    for (double value : kernel.values) {
        sum += value;
    }
    return sum;
}

// Mean squared distance to the center
static double getSecondMoment(const Kernel& kernel) {
    double result = 0;
    for (int y = 0; y < kernel.size; y++) {
        for (int x = 0; x < kernel.size; x++) {
            double dx = x - kernel.size/2;
            double dy = y - kernel.size/2;
            result += (dx*dx + dy*dy)*kernel.at(x, y);
        }
    }
    return result;
}

static double getPSNR(const Channel& a, const Channel& b, int border) {
    double sum = 0;
    int count = 0;
    for (int y = border; y < HEIGHT - border; y++) {
        for (int x = border; x < WIDTH - border; x++) {
            double diff = std::min(std::max(a[y*WIDTH + x], 0.0), 255.0) - b[y*WIDTH + x];
            sum += diff*diff;
            count++;
        }
    }
    return 10*std::log10(255*255/(sum/count));
}

// Sharp test scene of any size: gradient, blocks, stripes and discs
static double getSceneValue(double x, double y) {
    double value = 90 + 40*std::sin(x/37) + 30*std::cos(y/29);
    if (std::fmod(x + 1000, 48) < 20 && std::fmod(y + 1000, 40) < 16) {
        value = 215;
    }
    if (std::fmod(x + 1000, 64) > 50 && std::fmod(y + 1000, 10) < 5) {
        value = 25;
    }
    double dx = std::fmod(x + 1000, 80) - 40;
    double dy = std::fmod(y + 1000, 72) - 36;
    if (dx*dx + dy*dy < 100) {
        value = 170;
    }
    return value;
}

// Camera sees the scene outside of the frame too, so blur the infinite scene, then add noise and round like in 8-bit file
static void buildImages(const Kernel& kernel, Channel& sharp, Channel& blurred) {
    std::mt19937 generator(1);
    std::normal_distribution<double> noise(0, 0.5);
    sharp.resize(WIDTH*HEIGHT);
    blurred.resize(WIDTH*HEIGHT);
    const int center = kernel.size/2;
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            sharp[y*WIDTH + x] = getSceneValue(x, y);
            double sum = 0;
            for (int j = 0; j < kernel.size; j++) {
                for (int i = 0; i < kernel.size; i++) {
                    if (kernel.at(i, j) > 0) {
                        sum += kernel.at(i, j)*getSceneValue(x - (i - center), y - (j - center));
                    }
                }
            }
            blurred[y*WIDTH + x] = std::floor(sum + noise(generator) + 0.5);
        }
    }
}

// Returns improvement of PSNR in dB, border is not taken into account
static double getImprovement(const Kernel& kernel, const Solver& solver, double borderWidth, double smooth = SMOOTH) {
    Channel sharp, channel;
    buildImages(kernel, sharp, channel);
    const int border = kernel.size + 2;
    const double before = getPSNR(channel, sharp, border);

    Deconvolver deconvolver(2);
    deconvolver.setImageSize(WIDTH, HEIGHT);
    deconvolver.setKernel(kernel);
    deconvolver.restore(channel, solver, smooth, borderWidth);
    return getPSNR(channel, sharp, border) - before;
}

static void testFocusKernel() {
    const double radiuses[] = { 1.5, 2, 4.6, 5, 10, 20 };
    for (double radius : radiuses) {
        Kernel kernel = buildFocusKernel(radius, 20, 0);
        checkNear(getSum(kernel), 1, 1e-9, "sum");
        // Second moment of the disc is R^2/2, rounding to pixels adds 1/6
        checkNear(std::sqrt(2*(getSecondMoment(kernel) - 1.0/6)), radius, 0.1, "effective radius");
    }
    Kernel ring = buildFocusKernel(10, 10, 80);
    check(ring.at(ring.size/2 + 10, ring.size/2) > 2*ring.at(ring.size/2, ring.size/2), "correction makes the edge brighter");
    Kernel soft = buildFocusKernel(10, 10, -80);
    check(soft.at(soft.size/2 + 10, soft.size/2) < soft.at(soft.size/2, soft.size/2), "negative correction makes the edge darker");
    checkNear(getSum(buildFocusKernel(5, 0, 50)), 1, 1e-9, "zero feather gives no NaN");
}

static void testMotionKernel() {
    // Second moment of the line is L^2/12. Ends of the line are extended by half of a pixel
    const double angles[] = { 0, 30, 45, 90, 137 };
    for (double angle : angles) {
        Kernel kernel = buildMotionKernel(10, angle);
        checkNear(getSum(kernel), 1, 1e-9, "sum");
        checkNear(std::sqrt(12*getSecondMoment(kernel)), 21, 0.3, "effective length");
    }
    Kernel horizontal = buildMotionKernel(10, 0);
    check(horizontal.at(horizontal.size/2 + 8, horizontal.size/2) > 0, "angle 0 is horizontal");
    checkNear(horizontal.at(horizontal.size/2, horizontal.size/2 + 8), 0, 0, "angle 0 has nothing above the line");
}

static void testGaussianKernel() {
    const double sigmas[] = { 1, 2, 5, 10, 20 };
    for (double sigma : sigmas) {
        Kernel kernel = buildGaussianKernel(sigma);
        checkNear(getSum(kernel), 1, 1e-9, "sum");
        // It was 0.87*sigma when tails of the kernel were cut off
        checkNear(std::sqrt(getSecondMoment(kernel)/2)/sigma, 1, 0.03, "effective sigma / sigma");
    }
}

static void testTinyKernels() {
    checkNear(getSum(buildFocusKernel(0.1, 20, 0)), 1, 1e-9, "focus");
    checkNear(getSecondMoment(buildFocusKernel(0.1, 20, 0)), 0, 1e-9, "focus is a single point");
    checkNear(getSum(buildFocusKernel(0.1, 1, -99)), 1, 1e-9, "focus with negative correction");
    checkNear(getSum(buildMotionKernel(0.1, 45)), 1, 1e-9, "motion");
    checkNear(getSecondMoment(buildGaussianKernel(0.1)), 0, 1e-9, "gaussian is a single point");
}

static void testFftRoundTrip() {
    FftWorkspace::initThreads(2);
    FftWorkspace workspace(30, 14);
    std::vector<double> original(workspace.matrixSize);
    for (size_t i = 0; i < original.size(); i++) {
        original[i] = workspace.matrix[i] = double(i*7919%255);
    }
    workspace.forward();
    for (size_t i = 0; i < workspace.spectrumSize; i++) {
        workspace.spectrum[i][0] *= workspace.normalization;
        workspace.spectrum[i][1] *= workspace.normalization;
    }
    workspace.backward();
    double maxDiff = 0;
    for (size_t i = 0; i < original.size(); i++) {
        maxDiff = std::max(maxDiff, std::fabs(original[i] - workspace.matrix[i]));
    }
    checkNear(maxDiff, 0, 1e-9, "max difference after forward and backward FFT");
}

// Limits are a bit lower than the current results, so they catch any noticeable loss of quality
static void testRestoration() {
    const Kernel focus = buildFocusKernel(4, 20, 0);
    const Kernel motion = buildMotionKernel(6, 30);
    const Kernel gaussian = buildGaussianKernel(2);
    const TotalVariationSolver totalVariation(20);

    checkAtLeast(getImprovement(focus, WienerSolver(), 4), 4.3, "focus, Wiener, dB");
    checkAtLeast(getImprovement(focus, TikhonovSolver(), 4), 3, "focus, Tikhonov, dB");
    checkAtLeast(getImprovement(focus, totalVariation, 4), 8.5, "focus, Total Variation, dB");
    checkAtLeast(getImprovement(motion, WienerSolver(), 6), 5.8, "motion, Wiener, dB");
    checkAtLeast(getImprovement(motion, totalVariation, 6), 11.5, "motion, Total Variation, dB");
    checkAtLeast(getImprovement(gaussian, WienerSolver(), 2), 3.2, "gaussian, Wiener, dB");
    checkAtLeast(getImprovement(gaussian, totalVariation, 2), 5.1, "gaussian, Total Variation, dB");
}

// Real shake is not symmetric. If phase of the kernel is ignored, the image is not restored at all
static void testAsymmetricKernel() {
    Kernel kernel(5);
    for (int i = 0; i <= 5; i++) {
        kernel.at(5 + i, 5) = 1;
        kernel.at(5, 5 + i) = 0.5;
    }
    kernel.normalize();
    checkAtLeast(getImprovement(kernel, WienerSolver(), 5), 12, "Wiener, dB");
    checkAtLeast(getImprovement(kernel, TikhonovSolver(), 5), 11, "Tikhonov, dB");
    checkAtLeast(getImprovement(kernel, TotalVariationSolver(20), 5), 22, "Total Variation, dB");
}

static void testFlatImage() {
    std::vector<std::unique_ptr<Solver> > solvers;
    solvers.emplace_back(new WienerSolver());
    solvers.emplace_back(new TikhonovSolver());
    solvers.emplace_back(new TotalVariationSolver(20));

    Deconvolver deconvolver(2);
    deconvolver.setImageSize(64, 48);
    deconvolver.setKernel(buildFocusKernel(5, 20, 0));
    for (size_t i = 0; i < solvers.size(); i++) {
        Channel channel(64*48, 128);
        deconvolver.restore(channel, *solvers[i], SMOOTH, 5);
        checkNear(*std::min_element(channel.begin(), channel.end()), 128, 0.2, "min");
        checkNear(*std::max_element(channel.begin(), channel.end()), 128, 0.2, "max");
    }
}

// Kernel and borders can be bigger than the image
static void testSmallImages() {
    const int sizes[][2] = { {2, 2}, {2, 40}, {40, 2}, {16, 10} };
    const TotalVariationSolver totalVariation(10);
    const WienerSolver wiener;
    const Solver* solvers[] = { &totalVariation, &wiener };
    Deconvolver deconvolver(2);
    for (const int (&size)[2] : sizes) {
        for (const Solver* solver : solvers) {
            deconvolver.setImageSize(size[0], size[1]);
            deconvolver.setKernel(buildFocusKernel(30, 20, 0));
            Channel channel(size[0]*size[1], 100);
            deconvolver.restore(channel, *solver, SMOOTH, 30);
            bool isFinite = true;
            for (double value : channel) {
                isFinite = isFinite && std::isfinite(value);
            }
            check(isFinite, std::to_string(size[0]) + "x" + std::to_string(size[1]) + " has only finite values");
        }
    }
}

static void testLinearLight() {
    const LinearLight linearLight;
    bool isSame = true;
    bool isIncreasing = true;
    for (int i = 0; i < 256; i++) {
        isSame = isSame && linearLight.encode(linearLight.decode(i)) == i;
        isIncreasing = isIncreasing && (i == 0 || linearLight.decode(i) > linearLight.decode(i - 1));
    }
    check(isSame, "decode and encode give the same value");
    check(isIncreasing, "decode is increasing");
    checkNear(linearLight.decode(188)/255, 0.503, 0.001, "sRGB value 188 is about a half of the light");
    check(linearLight.encode(-10) == 0 && linearLight.encode(1000) == 255, "values out of the range are clipped");
    check(linearLight.encode(std::nan("")) == 0, "NaN is safe");
}

// Lens mixes light, so the image must be restored in linear light too
static void testRestorationOfRealBlur() {
    const LinearLight linearLight;
    const Kernel kernel = buildFocusKernel(4, 20, 0);
    const int center = kernel.size/2;
    Channel sharp(WIDTH*HEIGHT), blurred(WIDTH*HEIGHT);
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            double sum = 0;
            for (int j = 0; j < kernel.size; j++) {
                for (int i = 0; i < kernel.size; i++) {
                    sum += kernel.at(i, j)*linearLight.decode(int(getSceneValue(x - (i - center), y - (j - center))));
                }
            }
            sharp[y*WIDTH + x] = int(getSceneValue(x, y));
            blurred[y*WIDTH + x] = linearLight.encode(sum);
        }
    }

    Channel inLinearLight = blurred;
    Channel inFileScale = blurred;
    for (double& value : inLinearLight) {
        value = linearLight.decode(int(value));
    }
    Deconvolver deconvolver(2);
    deconvolver.setImageSize(WIDTH, HEIGHT);
    deconvolver.setKernel(kernel);
    deconvolver.restore(inLinearLight, WienerSolver(), SMOOTH, 4);
    deconvolver.restore(inFileScale, WienerSolver(), SMOOTH, 4);
    for (double& value : inLinearLight) {
        value = linearLight.encode(value);
    }
    checkAtLeast(getPSNR(inLinearLight, sharp, 20) - getPSNR(inFileScale, sharp, 20), 1, "advantage of linear light, dB");
}

static void testCancel() {
    Deconvolver deconvolver(2);
    deconvolver.setImageSize(64, 48);
    deconvolver.setKernel(buildFocusKernel(5, 20, 0));
    const Channel original(64*48, 77);
    Channel channel = original;

    int progressCount = 0;
    int checksCount = 0;
    bool result = deconvolver.restore(channel, TotalVariationSolver(1000000), SMOOTH, 5,
        [&](int) { progressCount++; },
        [&] { return ++checksCount > 3; });
    check(!result, "restore returns false");
    check(channel == original, "channel is not changed");
    check(progressCount > 0, "progress is reported");
}

int main() {
    const struct {
        const char* name;
        void (*run)();
    } tests[] = {
        { "Focus kernel", testFocusKernel },
        { "Motion kernel", testMotionKernel },
        { "Gaussian kernel", testGaussianKernel },
        { "Tiny kernels", testTinyKernels },
        { "FFT round trip", testFftRoundTrip },
        { "Blur and restore", testRestoration },
        { "Asymmetric kernel", testAsymmetricKernel },
        { "Flat image", testFlatImage },
        { "Small images", testSmallImages },
        { "Linear light", testLinearLight },
        { "Restoration of real blur", testRestorationOfRealBlur },
        { "Cancel", testCancel },
    };
    for (const auto& test : tests) {
        std::printf("%s\n", test.name);
        test.run();
    }
    std::printf("\n%s, failures: %d\n", failuresCount == 0 ? "PASSED" : "FAILED", failuresCount);
    return failuresCount == 0 ? 0 : 1;
}
