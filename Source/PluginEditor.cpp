#include "PluginEditor.h"
#include "PluginProcessor.h"

//==============================================================================
// Spectrum Analyzer
//==============================================================================
SpectrumAnalyzer::SpectrumAnalyzer(KFINParametricEQ& eqProcessor)
    : processorRef(eqProcessor), fft(fftOrder)
{
    initializeFFTData();
    setupParameterListeners();
    startTimerHz(30);
}

SpectrumAnalyzer::~SpectrumAnalyzer()
{
    removeParameterListeners();
}

void SpectrumAnalyzer::initializeFFTData()
{
    inputFftData.resize(fftSize * 2, 0.0f);
    outputFftData.resize(fftSize * 2, 0.0f);
    inputSpectrumData.resize(fftSize / 2, -100.0f);
    outputSpectrumData.resize(fftSize / 2, -100.0f);
}

void SpectrumAnalyzer::setupParameterListeners()
{
    const juce::StringArray parameters = {
        "LowCut Freq", "HiCut Freq", "LowCut Slope", "HiCut Slope",
        "Peak1 Freq", "Peak1 Gain", "Peak1 Q",
        "Peak2 Freq", "Peak2 Gain", "Peak2 Q",
        "Peak3 Freq", "Peak3 Gain", "Peak3 Q"
    };
    
    for (const auto& param : parameters)
    {
        processorRef.apvts.addParameterListener(param, this);
    }
}

void SpectrumAnalyzer::removeParameterListeners()
{
    const juce::StringArray parameters = {
        "LowCut Freq", "HiCut Freq", "LowCut Slope", "HiCut Slope",
        "Peak1 Freq", "Peak1 Gain", "Peak1 Q",
        "Peak2 Freq", "Peak2 Gain", "Peak2 Q",
        "Peak3 Freq", "Peak3 Gain", "Peak3 Q"
    };
    
    for (const auto& param : parameters)
    {
        processorRef.apvts.removeParameterListener(param, this);
    }
}

void SpectrumAnalyzer::parameterChanged(const juce::String& parameterID, float newValue)
{
    needsUpdate = true;
}

void SpectrumAnalyzer::pushBuffers(const juce::AudioBuffer<float>& inputBuffer, const juce::AudioBuffer<float>& outputBuffer)
{
    processBuffer(inputBuffer, inputFftData, 10.0f);
    processBuffer(outputBuffer, outputFftData, 10.0f);
    needsUpdate = true;
}

void SpectrumAnalyzer::processBuffer(const juce::AudioBuffer<float>& buffer, std::vector<float>& fftData, float gain)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    
    if (numChannels == 0 || numSamples == 0) return;
    
    for (int i = 0; i < numSamples; i++)
    {
        float sample = 0.0f;
        
        // average channels
        for (int ch = 0; ch < numChannels; ch++)
        {
            sample += buffer.getReadPointer(ch)[i];
        }
        sample = (sample / numChannels) * gain;
        
        // apply Hann window
        float window = 0.5f * (1.0f - std::cos(2.0f * juce::MathConstants<float>::pi * writePosition / (fftSize - 1)));
        fftData[writePosition] = sample * window;
        
        writePosition++;
        
        if (writePosition >= fftSize)
        {
            processFFT(fftData, (fftData == inputFftData) ? inputSpectrumData : outputSpectrumData);
            writePosition = 0;
        }
    }
}

void SpectrumAnalyzer::processFFT(std::vector<float>& fftData, std::vector<float>& spectrumData)
{
    // clear imaginary part
    std::fill(fftData.begin() + fftSize, fftData.end(), 0.0f);
    
    // perform FFT
    fft.performRealOnlyForwardTransform(fftData.data(), true);
    
    // calculate magnitude spectrum
    for (int i = 0; i < fftSize / 2; i++)
    {
        float real = fftData[i * 2];
        float imag = fftData[i * 2 + 1];
        float magnitude = std::sqrt(real * real + imag * imag);
        
        float normalizedMagnitude = magnitude / fftSize;
        float db = 20.0f * std::log10(normalizedMagnitude + 1e-10f);
        
        // apply frequency-dependent smoothing
        float smoothing = (i < 8) ? lowSmoothing : highSmoothing;
        spectrumData[i] = smoothing * spectrumData[i] + (1.0f - smoothing) * db;
    }
}

void SpectrumAnalyzer::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    
    // draw background and border
    g.setColour(juce::Colour(0xff1e1e1e));
    g.fillRoundedRectangle(bounds, 4.0f);
    
    g.setColour(juce::Colours::grey.withAlpha(0.5f));
    g.drawRoundedRectangle(bounds, 4.0f, 1.0f);
    
    // draw components
    drawGrid(g);
    drawSpectrum(g);
    drawFrequencyResponse(g);
}

void SpectrumAnalyzer::timerCallback()
{
    if (needsUpdate)
    {
        repaint();
        needsUpdate = false;
    }
}

void SpectrumAnalyzer::drawGrid(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced(2.0f);
    
    g.setColour(juce::Colours::grey.withAlpha(0.4f));
    
    // frequency grid lines
    const std::vector<float> frequencies = {
        20.0f, 30.0f, 50.0f, 80.0f, 100.0f, 200.0f, 300.0f, 500.0f, 800.0f,
        1000.0f, 2000.0f, 3000.0f, 5000.0f, 8000.0f, 10000.0f, 20000.0f
    };
    
    for (auto freq : frequencies)
    {
        float x = frequencyToX(freq, bounds);
        g.drawVerticalLine(static_cast<int>(x), bounds.getY(), bounds.getBottom());
    }
    
    // amplitude grid lines
    const std::vector<float> amplitudes = {
        -60.0f, -40.0f, -30.0f, -20.0f, -12.0f, -6.0f, 0.0f, 6.0f, 24.0f
    };
    
    for (auto amp : amplitudes)
    {
        float y = amplitudeToY(amp, bounds);
        g.drawHorizontalLine(static_cast<int>(y), bounds.getX(), bounds.getRight());
    }
    
    // frequency labels
    g.setColour(juce::Colours::lightgrey);
    g.setFont(11.0f);
    
    const std::vector<float> labelFrequencies = {
        50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f
    };
    
    for (auto freq : labelFrequencies)
    {
        float x = frequencyToX(freq, bounds);
        juce::String label = freq < 1000.0f ?
            juce::String(freq, 0) + " Hz" :
            juce::String(freq / 1000.0f, 1) + " kHz";
            
        g.drawText(label, static_cast<int>(x) - 25, static_cast<int>(bounds.getBottom()) - 18,
                   50, 15, juce::Justification::centred);
    }
    
    // amplitude labels
    const std::vector<float> labelAmplitudes = {
        -60.0f, -40.0f, -20.0f, -12.0f, -6.0f, 0.0f, 6.0f, 24.0f
    };
    
    for (auto amp : labelAmplitudes)
    {
        float y = amplitudeToY(amp, bounds);
        juce::String label = juce::String(amp);
        if (amp > 0) label = "+" + label;
        label += " dB";
        
        g.drawText(label, static_cast<int>(bounds.getX()) + 8, static_cast<int>(y) - 8,
                   35, 16, juce::Justification::left);
    }
}

float SpectrumAnalyzer::frequencyToX(float freq, juce::Rectangle<float> bounds) const
{
    float normalizedX = std::log(freq / 20.0f) / std::log(20000.0f / 20.0f);
    return bounds.getX() + normalizedX * bounds.getWidth();
}

float SpectrumAnalyzer::amplitudeToY(float amp, juce::Rectangle<float> bounds) const
{
    float normalizedY = 1.0f - (amp + 60.0f) / 84.0f;
    return bounds.getY() + normalizedY * bounds.getHeight();
}

void SpectrumAnalyzer::drawSpectrum(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced(2.0f);
    
    // draw input spectrum
    juce::Path inputPath = createSpectrumPath(inputSpectrumData, bounds);
    g.setColour(juce::Colours::lightgrey.withAlpha(0.6f));
    g.strokePath(inputPath, juce::PathStrokeType(1.2f));
    
    // draw output spectrum
    juce::Path outputPath = createSpectrumPath(outputSpectrumData, bounds);
    g.setColour(juce::Colours::cyan.withAlpha(0.9f));
    g.strokePath(outputPath, juce::PathStrokeType(1.8f));
}

juce::Path SpectrumAnalyzer::createSpectrumPath(const std::vector<float>& spectrumData, juce::Rectangle<float> bounds)
{
    juce::Path path;
    const int numPoints = 800;
    const float dbMin = -60.0f;
    const float dbMax = 24.0f;
    
    bool started = false;
    
    for (int point = 0; point < numPoints; point++)
    {
        float normalizedX = static_cast<float>(point) / (numPoints - 1);
        float freq = 20.0f * std::pow(20000.0f / 20.0f, normalizedX);
        
        float magnitudeDB = interpolatedMagnitudeAtFrequency(spectrumData, freq, dbMin, dbMax);
        
        float x = bounds.getX() + normalizedX * bounds.getWidth();
        float normalizedY = 1.0f - (magnitudeDB - dbMin) / (dbMax - dbMin);
        float y = bounds.getY() + normalizedY * bounds.getHeight();
        
        if (!started)
        {
            path.startNewSubPath(x, y);
            started = true;
        }
        else
        {
            path.lineTo(x, y);
        }
    }
    
    return path;
}

float SpectrumAnalyzer::interpolatedMagnitudeAtFrequency(const std::vector<float>& spectrumData, float freq, float dbMin, float dbMax)
{
    float binIndexFloat = (freq * fftSize) / processorRef.getSampleRate();
    int binIndex1 = juce::jlimit(1, fftSize / 2 - 2, static_cast<int>(binIndexFloat));
    int binIndex2 = binIndex1 + 1;
    float fraction = binIndexFloat - binIndex1;
    
    float magnitudeDB1 = juce::jlimit(dbMin, dbMax, spectrumData[binIndex1]);
    float magnitudeDB2 = juce::jlimit(dbMin, dbMax, spectrumData[binIndex2]);
    
    return magnitudeDB1 + fraction * (magnitudeDB2 - magnitudeDB1);
}

void SpectrumAnalyzer::drawFrequencyResponse(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced(2.0f);
    auto magnitudes = processorRef.getFrequencyResponseMagnitudes();
    
    if (magnitudes.size() < 2) return;
    
    juce::Path path = createFrequencyResponsePath(magnitudes, bounds);
    g.setColour(juce::Colours::orange.withAlpha(0.9f));
    g.strokePath(path, juce::PathStrokeType(2.5f));
}

juce::Path SpectrumAnalyzer::createFrequencyResponsePath(const juce::Array<float>& magnitudes, juce::Rectangle<float> bounds)
{
    juce::Path path;
    const float dbMin = -60.0f;
    const float dbMax = 24.0f;
    
    for (int i = 0; i < magnitudes.size(); i++)
    {
        float normalizedX = static_cast<float>(i) / (magnitudes.size() - 1);
        float magDB = juce::jlimit(dbMin, dbMax, juce::Decibels::gainToDecibels(magnitudes[i]));
        
        float x = bounds.getX() + normalizedX * bounds.getWidth();
        float normalizedY = 1.0f - (magDB - dbMin) / (dbMax - dbMin);
        float y = bounds.getY() + normalizedY * bounds.getHeight();
        
        if (i == 0) path.startNewSubPath(x, y);
        else path.lineTo(x, y);
    }
    
    return path;
}

//==============================================================================
// Main Editor
//==============================================================================
KFINParametricEQEditor::KFINParametricEQEditor(KFINParametricEQ& p)
    : AudioProcessorEditor(&p), processorRef(p), spectrumAnalyzer(p)
{
    setupControls();
    addAndMakeVisible(spectrumAnalyzer);
    setSize(2000, 1000);
}

void KFINParametricEQEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colours::black);
    g.setColour(juce::Colours::white);
    g.setFont(20.0f);
    g.drawFittedText("KFIN Parametric EQ", getLocalBounds().removeFromTop(40),
                     juce::Justification::centred, 1);
}

void KFINParametricEQEditor::resized()
{
    const int margin = 20;
    auto area = getLocalBounds().reduced(margin);

    // title space
    area.removeFromTop(40);

    // spectrum analyzer takes top section
    auto analyzerArea = area.removeFromTop(450);
    spectrumAnalyzer.setBounds(analyzerArea);

    // remaining area for controls
    layoutControls(area.reduced(0, 10));
}

void KFINParametricEQEditor::setupControls()
{

    // setup sliders
    setupSlider(lowCutFreq, "LowCut Freq", "LowCut");
    setupSlider(highCutFreq, "HiCut Freq", "HighCut");
    
    setupSlider(peak1Freq, "Peak1 Freq", "Peak1 Freq");
    setupSlider(peak1Gain, "Peak1 Gain", "Peak1 Gain");
    setupSlider(peak1Q, "Peak1 Q", "Peak1 Q");

    setupSlider(peak2Freq, "Peak2 Freq", "Peak2 Freq");
    setupSlider(peak2Gain, "Peak2 Gain", "Peak2 Gain");
    setupSlider(peak2Q, "Peak2 Q", "Peak2 Q");

    setupSlider(peak3Freq, "Peak3 Freq", "Peak3 Freq");
    setupSlider(peak3Gain, "Peak3 Gain", "Peak3 Gain");
    setupSlider(peak3Q, "Peak3 Q", "Peak3 Q");

    // setup slope comboboxes
    setupSlopeComboBox(lowCutSlope, "LowCut Slope", lowCutSlopeLabel, "LowCut Slope");
    setupSlopeComboBox(highCutSlope, "HiCut Slope", highCutSlopeLabel, "HighCut Slope");
}

void KFINParametricEQEditor::setupSlider(SliderWithLabel& sliderWithLabel, const juce::String& paramID, const juce::String& labelText)
{
    setSliderStyle(sliderWithLabel.slider);
    setLabelStyle(sliderWithLabel.label, labelText);
    addAndMakeVisible(sliderWithLabel.slider);
    addAndMakeVisible(sliderWithLabel.label);

    createSliderAttachment(paramID, sliderWithLabel.slider);
}

void KFINParametricEQEditor::setupSlopeComboBox(juce::ComboBox& comboBox, const juce::String& paramID,
                                               juce::Label& label, const juce::String& labelText)
{
    comboBox.clear();
    comboBox.addItem("12 dB/Oct", 1);
    comboBox.addItem("24 dB/Oct", 2);
    comboBox.addItem("36 dB/Oct", 3);
    comboBox.addItem("48 dB/Oct", 4);
    
    setLabelStyle(label, labelText);
    
    addAndMakeVisible(comboBox);
    addAndMakeVisible(label);

    if (paramID == "LowCut Slope") lowCutSlopeAttachment = std::make_unique<ComboBoxAttachment>(processorRef.apvts, paramID, comboBox);
    else highCutSlopeAttachment = std::make_unique<ComboBoxAttachment>(processorRef.apvts, paramID, comboBox);
}

void KFINParametricEQEditor::createSliderAttachment(const juce::String& paramID, juce::Slider& slider)
{
    auto attachment = std::make_unique<SliderAttachment>(processorRef.apvts, paramID, slider);
    
    // store attachment based on parameter ID
    if (paramID == "LowCut Freq") lowCutFreqAttachment = std::move(attachment);
    else if (paramID == "HiCut Freq") highCutFreqAttachment = std::move(attachment);
    else if (paramID == "Peak1 Freq") peak1FreqAttachment = std::move(attachment);
    else if (paramID == "Peak1 Gain") peak1GainAttachment = std::move(attachment);
    else if (paramID == "Peak1 Q") peak1QAttachment = std::move(attachment);
    else if (paramID == "Peak2 Freq") peak2FreqAttachment = std::move(attachment);
    else if (paramID == "Peak2 Gain") peak2GainAttachment = std::move(attachment);
    else if (paramID == "Peak2 Q") peak2QAttachment = std::move(attachment);
    else if (paramID == "Peak3 Freq") peak3FreqAttachment = std::move(attachment);
    else if (paramID == "Peak3 Gain") peak3GainAttachment = std::move(attachment);
    else if (paramID == "Peak3 Q") peak3QAttachment = std::move(attachment);
}

void KFINParametricEQEditor::layoutControls(juce::Rectangle<int> area)
{
    const int labelHeight = 20;
    const int sliderHeight = 80;
    const int rowSpacing = 10;
    const int colSpacing = 15;
    const int margin = 20;

    // low/high cut section
    auto cutArea = area.removeFromTop(sliderHeight + labelHeight + 40);
    layoutCutControls(cutArea, margin, labelHeight, sliderHeight);

    // peak filters section
    auto peaksArea = area.reduced(0, 20);
    layoutPeakControls(peaksArea, margin, labelHeight, sliderHeight, rowSpacing, colSpacing);
}

void KFINParametricEQEditor::layoutCutControls(juce::Rectangle<int> area, int margin, int labelHeight, int sliderHeight)
{
    const int cutWidth = (getWidth() - 3 * margin) / 2;
    const int cutSliderY = area.getY() + labelHeight;
    const int comboWidth = cutWidth / 2;
    const int comboXOffset = (cutWidth - comboWidth) / 2;
    const int comboY = cutSliderY + sliderHeight + 5;

    // low Cut
    lowCutFreq.label.setBounds(margin, area.getY(), cutWidth, labelHeight);
    lowCutFreq.slider.setBounds(margin, cutSliderY, cutWidth, sliderHeight);
    lowCutSlopeLabel.setBounds(margin + comboXOffset, comboY, comboWidth, labelHeight);
    lowCutSlope.setBounds(margin + comboXOffset, comboY + labelHeight, comboWidth, 20);

    // high Cut
    highCutFreq.label.setBounds(margin + cutWidth + margin, area.getY(), cutWidth, labelHeight);
    highCutFreq.slider.setBounds(margin + cutWidth + margin, cutSliderY, cutWidth, sliderHeight);
    highCutSlopeLabel.setBounds(margin + cutWidth + margin + comboXOffset, comboY, comboWidth, labelHeight);
    highCutSlope.setBounds(margin + cutWidth + margin + comboXOffset, comboY + labelHeight, comboWidth, 20);
}

void KFINParametricEQEditor::layoutPeakControls(juce::Rectangle<int> area, int margin, int labelHeight,
                                               int sliderHeight, int rowSpacing, int colSpacing)
{
    auto makeRow = [&](int y, SliderWithLabel& a, SliderWithLabel& b, SliderWithLabel& c)
    {
        const int w = (getWidth() - 2 * margin - 2 * colSpacing) / 3;
        const int labelY = y;
        const int sliderY = y + labelHeight;

        a.label.setBounds(margin + 0 * (w + colSpacing), labelY, w, labelHeight);
        b.label.setBounds(margin + 1 * (w + colSpacing), labelY, w, labelHeight);
        c.label.setBounds(margin + 2 * (w + colSpacing), labelY, w, labelHeight);

        a.slider.setBounds(margin + 0 * (w + colSpacing), sliderY, w, sliderHeight);
        b.slider.setBounds(margin + 1 * (w + colSpacing), sliderY, w, sliderHeight);
        c.slider.setBounds(margin + 2 * (w + colSpacing), sliderY, w, sliderHeight);
    };

    int peakStartY = area.getY();
    makeRow(peakStartY, peak1Freq, peak2Freq, peak3Freq);
    makeRow(peakStartY + sliderHeight + labelHeight + rowSpacing, peak1Gain, peak2Gain, peak3Gain);
    makeRow(peakStartY + 2 * (sliderHeight + labelHeight + rowSpacing), peak1Q, peak2Q, peak3Q);
}

void KFINParametricEQEditor::setSliderStyle(juce::Slider& slider)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, true, 60, 20);
}

void KFINParametricEQEditor::setLabelStyle(juce::Label& label, const juce::String& text)
{
    label.setText(text, juce::dontSendNotification);
    label.setColour(juce::Label::textColourId, juce::Colours::white);
    label.setJustificationType(juce::Justification::centred);
}
