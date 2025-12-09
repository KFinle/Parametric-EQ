#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

// Forward declaration
class KFINParametricEQEditor;

//==============================================================================
class SpectrumAnalyzer : public juce::Component,
                        private juce::Timer,
                        private juce::AudioProcessorValueTreeState::Listener
{
public:
    SpectrumAnalyzer(KFINParametricEQ& eqProcessor);
    ~SpectrumAnalyzer() override;
    
    void paint(juce::Graphics& g) override;
    void timerCallback() override;
    
    // get both input and output for comparison
    void pushBuffers(const juce::AudioBuffer<float>& inputBuffer, const juce::AudioBuffer<float>& outputBuffer);

private:
    KFINParametricEQ& processorRef;
    
    // FFT data
    juce::dsp::FFT fft;
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;
    std::vector<float> inputFftData;
    std::vector<float> outputFftData;
    std::vector<float> inputSpectrumData;
    std::vector<float> outputSpectrumData;
    int writePosition = 0;

    float lowSmoothing = 0.85f;
    float highSmoothing = 0.75f;
    
    // parameter change
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    bool needsUpdate = true;
    
    // drawing methods
    void drawFrequencyResponse(juce::Graphics& g);
    void drawSpectrum(juce::Graphics& g);
    void drawGrid(juce::Graphics& g);
    
    // FFT processing
    void processFFT(std::vector<float>& fftData, std::vector<float>& spectrumData);
    void processBuffer(const juce::AudioBuffer<float>& buffer, std::vector<float>& fftData, float gain);
    
    // helper methods
    void initializeFFTData();
    void setupParameterListeners();
    void removeParameterListeners();
    
    // coordinate conversion
    float frequencyToX(float freq, juce::Rectangle<float> bounds) const;
    float amplitudeToY(float amp, juce::Rectangle<float> bounds) const;
    
    // path creation
    juce::Path createSpectrumPath(const std::vector<float>& spectrumData, juce::Rectangle<float> bounds);
    juce::Path createFrequencyResponsePath(const juce::Array<float>& magnitudes, juce::Rectangle<float> bounds);
    float interpolatedMagnitudeAtFrequency(const std::vector<float>& spectrumData, float freq, float dbMin, float dbMax);
};

//==============================================================================
class KFINParametricEQEditor : public juce::AudioProcessorEditor
{
public:
    explicit KFINParametricEQEditor(KFINParametricEQ&);
    ~KFINParametricEQEditor() override = default;

    void paint(juce::Graphics&) override;
    void resized() override;

    void pushBuffersToVisualizer(const juce::AudioBuffer<float>& inputBuffer, const juce::AudioBuffer<float>& outputBuffer)
    {
        spectrumAnalyzer.pushBuffers(inputBuffer, outputBuffer);
    }

private:
    KFINParametricEQ& processorRef;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct SliderWithLabel
    {
        juce::Slider slider;
        juce::Label label;
    };

    // control groups
    SliderWithLabel lowCutFreq, highCutFreq;
    SliderWithLabel peak1Freq, peak1Gain, peak1Q;
    SliderWithLabel peak2Freq, peak2Gain, peak2Q;
    SliderWithLabel peak3Freq, peak3Gain, peak3Q;

    juce::ComboBox lowCutSlope, highCutSlope;
    juce::Label lowCutSlopeLabel, highCutSlopeLabel;

    // attachments
    std::unique_ptr<SliderAttachment> lowCutFreqAttachment, highCutFreqAttachment;
    std::unique_ptr<SliderAttachment> peak1FreqAttachment, peak1GainAttachment, peak1QAttachment;
    std::unique_ptr<SliderAttachment> peak2FreqAttachment, peak2GainAttachment, peak2QAttachment;
    std::unique_ptr<SliderAttachment> peak3FreqAttachment, peak3GainAttachment, peak3QAttachment;
    std::unique_ptr<ComboBoxAttachment> lowCutSlopeAttachment, highCutSlopeAttachment;

    SpectrumAnalyzer spectrumAnalyzer;

    // setup methods
    void setupControls();
    void setupSlider(SliderWithLabel& sliderWithLabel, const juce::String& paramID, const juce::String& labelText);
    void setupSlopeComboBox(juce::ComboBox& comboBox, const juce::String& paramID,
                           juce::Label& label, const juce::String& labelText);
    void createSliderAttachment(const juce::String& paramID, juce::Slider& slider);
    
    // layout methods
    void layoutControls(juce::Rectangle<int> area);
    void layoutCutControls(juce::Rectangle<int> area, int margin, int labelHeight, int sliderHeight);
    void layoutPeakControls(juce::Rectangle<int> area, int margin, int labelHeight,
                           int sliderHeight, int rowSpacing, int colSpacing);
    
    // style methods
    void setSliderStyle(juce::Slider& slider);
    void setLabelStyle(juce::Label& label, const juce::String& text);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KFINParametricEQEditor)
};
