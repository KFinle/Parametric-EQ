# Parametric EQ — A Clean, Modern Parametric Equalizer (JUCE / C++)

This parametric EQ is a lightweight, high-performance equalizer plugin built in modern C++ using the JUCE framework.  
It’s designed as a reference implementation for real-time DSP work, plugin architecture experimentation, and GUI development.

The project demonstrates **filter design**, **parameter automation**, **spectrum visualization**, and **reliable real-time processing**.

![Parametric EQ Screenshot](ParametricEQHero.png)


---

## Features

### Fully Parametric EQ
- **3 sweepable parametric peak filters**
- **Configurable Low-Cut & High-Cut filters**
- Slopes from **12 dB/oct** up to **48 dB/oct**
- Adjustable **frequency**, **gain**, and **Q** for each band

### Real-Time FFT Display
- Smooth FFT spectrum analyzer
- Gain-compensated display for easy mixing decisions
- Visual overlay of filter curves

### Intuitive GUI
- Minimal, modern interface
- Rotary controls with numerical readouts
- Dropdown slope selectors
- Real-time interaction with zero audible artifacts

---

## DSP Architecture

### Filter Design
Each EQ band is built from RBJ-style biquad coefficient generation:

- **High-pass / low-pass**  
- **Peak EQ** filters  
- High-order slopes using cascaded stages  

All calculations are safe for realtime audio threads, avoiding heap allocation and expensive branching.

### Automation
- Host automation-friendly APVTS parameter layout  
- Thread-safe updates for filter coefficients  

### FFT Engine
- Windowed FFT for analysis  
- Curve rendering synchronized to the GUI thread  

---

## Technologies Used

- **C++20**
- **JUCE**
- **Xcode / CMake build support**

---

## Current Status

The plugin is stable and fully functional.  
Future improvements may include:

- Preset manager  
- Mid/Side EQ mode  
- Oversampling toggle for high-Q designs  

---

## Why This Project Exists

This EQ was originally developed as a baseline DSP study tool — a clean environment to:

- Test biquad behavior  
- Prototype GUI layouts  
- Validate smoothing & automation strategies  
- Build confidence in plugin-format deployment

---

## License

This project is currently closed-source and intended for portfolio use only.

---

[https://finleyaud.io](www.finleyaud.io)

