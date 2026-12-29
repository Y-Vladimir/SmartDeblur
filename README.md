SmartDeblur 1.28
===========

SmartDeblur is a tool for restoring defocused and blurred images.
<br/>Written in C++ using Qt.
<br/>Algorithm based on several deconvolution techniques (Wiener, Tikhonov, Total Variation prior). Supported defect types are:
<ul>
    <li>Out of Focus blur (with kernel deep tuning)</li>
    <li>Motion blur</li>
    <li>Gaussian blur</li>
</ul>
SmartDeblur uses the FFTW library to provide its fast fourier tranformation implementation.
<br/>See <a href="http://fftw.org/">fftw.org</a> for details.
All source files are under the GPL v3 license.<br/>
<p>Author: <b>Vladimir Yuzhikov</b> (yuvladimir@gmail.com)

Detailed description of algorithms and methods you can see at my articles:<br/>
<a href="https://yuzhikov.com/articles/BlurredImagesRestoration1.htm">Restoration of defocused and blurred images (part 1) - Theory</a><br/>
<a href="https://yuzhikov.com/articles/BlurredImagesRestoration2.htm">Restoration of defocused and blurred images (part 2) - Practice</a><br/>


Sceenshots
==========
Main Window:
![Main Window](https://habrastorage.org/storage2/fb7/6ce/ee9/fb76ceee92de9cf664991fed9a54b0bc.png)

Features
========
<ul>
    <li>High speed. Processing a 2048*1500 pixel image takes about 300ms in the Preview mode (when
        adjustment sliders can move). High-quality processing takes several seconds
    </li>
    <li>Real-time parameters changes applying (without any preview button)</li>
    <li>Full resolution processing (without small preview window)</li>
    <li>Deep tuning of kernel parameters</li>
    <li>Easy and friendly user interface</li>
    <li>Help screen with image example</li>
    <li>Deconvolution methods: Wiener, Tikhonov, Total Variation prior</li>
</ul>

Build
=====
You need CMake, Qt 5 or Qt 6 and FFTW 3. On Ubuntu:

    sudo apt-get install cmake g++ qt6-base-dev libgl1-mesa-dev libfftw3-dev
    cmake -S . -B build
    cmake --build build --parallel
    ctest --test-dir build --output-on-failure

The deconvolution engine is in `src/engine`, it doesn't depend on Qt. `src/SmartDeblur.pro` can be used to build the application by qmake.

The package for macOS is built by the "Package for macOS" workflow, it is started manually on the Actions page.

Download
========
Version 1.28, Windows 10 or later (64-bit): <br/>
[SmartDeblur-1.28-win.zip](https://github.com/Y-Vladimir/SmartDeblur/raw/master/dist/SmartDeblur-1.28-win.zip)

Version 1.27, older Windows and Mac OS X: <br/>
[SmartDeblur-1.27-win.zip](https://github.com/Y-Vladimir/SmartDeblur/raw/master/dist/SmartDeblur-1.27-win.zip)<br/>
[SmartDeblur-1.27-mac.dmg](https://github.com/Y-Vladimir/SmartDeblur/raw/master/dist/SmartDeblur-1.27-mac.dmg)

License
========
SmartDeblur is provided under the GPL v3 license
