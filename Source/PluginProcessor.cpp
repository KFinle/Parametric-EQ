/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
KFINParametricEQ::KFINParametricEQ()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       )
#endif
{
}

KFINParametricEQ::~KFINParametricEQ()
{
}

//==============================================================================
const juce::String KFINParametricEQ::getName() const
{
    return JucePlugin_Name;
}

bool KFINParametricEQ::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool KFINParametricEQ::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool KFINParametricEQ::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double KFINParametricEQ::getTailLengthSeconds() const
{
    return 0.0;
}

int KFINParametricEQ::getNumPrograms()
{
    return 1;
}

int KFINParametricEQ::getCurrentProgram()
{
    return 0;
}

void KFINParametricEQ::setCurrentProgram (int index)
{
}

const juce::String KFINParametricEQ::getProgramName (int index)
{
    return {};
}

void KFINParametricEQ::changeProgramName (int index, const juce::String& newName)
{
}

//==============================================================================
void KFINParametricEQ::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec processSpec;
    processSpec.maximumBlockSize = samplesPerBlock;
    processSpec.numChannels = 1;
    processSpec.sampleRate = sampleRate;
    
    left_chain.prepare(processSpec);
    right_chain.prepare(processSpec);
    
    left_chain.reset();
    right_chain.reset();
    
    updateFilters();
}

void KFINParametricEQ::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool KFINParametricEQ::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
  #endif
}
#endif

void KFINParametricEQ::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();
    
    // clear output channels if needed
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());
    
    updateFilters();
    
    // create input copy for FFT analysis before processing
    juce::AudioBuffer<float> inputCopy;
    inputCopy.makeCopyOf(buffer);
    
    // process audio
    juce::dsp::AudioBlock<float> block(buffer);
    auto leftBlock = block.getSingleChannelBlock(0);
    auto rightBlock = block.getSingleChannelBlock(1);
    
    juce::dsp::ProcessContextReplacing<float> leftContext(leftBlock);
    juce::dsp::ProcessContextReplacing<float> rightContext(rightBlock);
    
    left_chain.process(leftContext);
    right_chain.process(rightContext);
    
    // send buffers to visualizer
    if (auto* editor = dynamic_cast<KFINParametricEQEditor*>(getActiveEditor()))
    {
        editor->pushBuffersToVisualizer(inputCopy, buffer);
    }
}

//==============================================================================
bool KFINParametricEQ::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* KFINParametricEQ::createEditor()
{
    return new KFINParametricEQEditor (*this);
}

//==============================================================================
void KFINParametricEQ::getStateInformation (juce::MemoryBlock& destData)
{
}

void KFINParametricEQ::setStateInformation (const void* data, int sizeInBytes)
{
}

//==============================================================================
// filter Chain Management
ChainSettings getChainSettings(juce::AudioProcessorValueTreeState& apvts)
{
    ChainSettings settings;
    
    settings.low_cut_freq   = apvts.getRawParameterValue("LowCut Freq")->load();
    settings.high_cut_freq  = apvts.getRawParameterValue("HiCut Freq")->load();
    settings.peak1_freq     = apvts.getRawParameterValue("Peak1 Freq")->load();
    settings.peak1_gain_db  = apvts.getRawParameterValue("Peak1 Gain")->load();
    settings.peak1_q        = apvts.getRawParameterValue("Peak1 Q")->load();
    settings.peak2_freq     = apvts.getRawParameterValue("Peak2 Freq")->load();
    settings.peak2_gain_db  = apvts.getRawParameterValue("Peak2 Gain")->load();
    settings.peak2_q        = apvts.getRawParameterValue("Peak2 Q")->load();
    settings.peak3_freq     = apvts.getRawParameterValue("Peak3 Freq")->load();
    settings.peak3_gain_db  = apvts.getRawParameterValue("Peak3 Gain")->load();
    settings.peak3_q        = apvts.getRawParameterValue("Peak3 Q")->load();
    settings.low_cut_slope  = static_cast<Slope>(apvts.getRawParameterValue("LowCut Slope")->load());
    settings.high_cut_slope = static_cast<Slope>(apvts.getRawParameterValue("HiCut Slope")->load());

    return settings;
}

void KFINParametricEQ::updateCoefficients(Coefficients& old, const Coefficients& replacements)
{
    *old = *replacements;
}

void KFINParametricEQ::updatePeakFilter(const ChainSettings& chainSettings)
{
    auto makePeakCoefficients = [this](float freq, float q, float gainDb) {
        return juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            getSampleRate(), freq, q, juce::Decibels::decibelsToGain(gainDb));
    };
    
    auto peak1Coeffs = makePeakCoefficients(chainSettings.peak1_freq, chainSettings.peak1_q, chainSettings.peak1_gain_db);
    auto peak2Coeffs = makePeakCoefficients(chainSettings.peak2_freq, chainSettings.peak2_q, chainSettings.peak2_gain_db);
    auto peak3Coeffs = makePeakCoefficients(chainSettings.peak3_freq, chainSettings.peak3_q, chainSettings.peak3_gain_db);
    
    updateCoefficients(left_chain.get<ChainPositions::Peak1>().coefficients, peak1Coeffs);
    updateCoefficients(left_chain.get<ChainPositions::Peak2>().coefficients, peak2Coeffs);
    updateCoefficients(left_chain.get<ChainPositions::Peak3>().coefficients, peak3Coeffs);
    
    updateCoefficients(right_chain.get<ChainPositions::Peak1>().coefficients, peak1Coeffs);
    updateCoefficients(right_chain.get<ChainPositions::Peak2>().coefficients, peak2Coeffs);
    updateCoefficients(right_chain.get<ChainPositions::Peak3>().coefficients, peak3Coeffs);
}

void KFINParametricEQ::updateLowCutFilters(const ChainSettings& chainSettings)
{
    auto lowCutCoeffs = juce::dsp::FilterDesign<float>::designIIRHighpassHighOrderButterworthMethod(
        chainSettings.low_cut_freq, getSampleRate(), 2 * (chainSettings.low_cut_slope + 1));
    
    updateCutFilter(left_chain.get<ChainPositions::LowCut>(), lowCutCoeffs, chainSettings.low_cut_slope);
    updateCutFilter(right_chain.get<ChainPositions::LowCut>(), lowCutCoeffs, chainSettings.low_cut_slope);
}

void KFINParametricEQ::updateHighCutFilters(const ChainSettings& chainSettings)
{
    auto highCutCoeffs = juce::dsp::FilterDesign<float>::designIIRLowpassHighOrderButterworthMethod(
        chainSettings.high_cut_freq, getSampleRate(), 2 * (chainSettings.high_cut_slope + 1));
    
    updateCutFilter(left_chain.get<ChainPositions::HiCut>(), highCutCoeffs, chainSettings.high_cut_slope);
    updateCutFilter(right_chain.get<ChainPositions::HiCut>(), highCutCoeffs, chainSettings.high_cut_slope);
}

void KFINParametricEQ::updateFilters()
{
    auto chainSettings = getChainSettings(apvts);
    updateLowCutFilters(chainSettings);
    updatePeakFilter(chainSettings);
    updateHighCutFilters(chainSettings);
}

//==============================================================================
// parameter Layout
juce::AudioProcessorValueTreeState::ParameterLayout KFINParametricEQ::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    
    // frequency range setup
    auto freqRange = juce::NormalisableRange<float>(20.f, 20000.f, 1.f, 0.2f);
    auto gainRange = juce::NormalisableRange<float>(-24.f, 24.f, 0.5f, 1.f);
    auto qRange = juce::NormalisableRange<float>(0.5f, 10.f, 0.05f, 1.f);
    
    // low cut
    layout.add(std::make_unique<juce::AudioParameterFloat>("LowCut Freq", "LowCut Freq", freqRange, 20.f));
    
    // high cut
    layout.add(std::make_unique<juce::AudioParameterFloat>("HiCut Freq", "HiCut Freq", freqRange, 20000.f));
    
    // peak filters
    auto addPeakFilter = [&](const juce::String& name, float defaultFreq) {
        layout.add(std::make_unique<juce::AudioParameterFloat>(name + " Freq", name + " Freq", freqRange, defaultFreq));
        layout.add(std::make_unique<juce::AudioParameterFloat>(name + " Gain", name + " Gain", gainRange, 0.0f));
        layout.add(std::make_unique<juce::AudioParameterFloat>(name + " Q", name + " Q", qRange, 1.f));
    };
    
    addPeakFilter("Peak1", 500.f);
    addPeakFilter("Peak2", 750.f);
    addPeakFilter("Peak3", 1200.f);
    
    // slope choices
    juce::StringArray slopeChoices;
    for (int i = 0; i < 4; i++)
    {
        slopeChoices.add(juce::String(12 + i * 12) + " db/Oct");
    }
    
    layout.add(std::make_unique<juce::AudioParameterChoice>("LowCut Slope", "LowCut Slope", slopeChoices, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>("HiCut Slope", "HiCut Slope", slopeChoices, 0));
    
    return layout;
}

//==============================================================================
// frequency response analysis
float KFINParametricEQ::calculateFilterMagnitudeAtFrequency(double freq, double sampleRate)
{
    auto chainSettings = getChainSettings(apvts);
    float magnitude = 1.0f;
    
    // low cut response
    if (chainSettings.low_cut_freq < 20000.0f)
    {
        int order = 2 * (chainSettings.low_cut_slope + 1);
        float normalizedFreq = freq / chainSettings.low_cut_freq;
        
        if (freq <= chainSettings.low_cut_freq) {
            magnitude *= std::pow(normalizedFreq, order);
        }
    }
    
    // peak filters response
    auto calculatePeakResponse = [](double freq, double centerFreq, double gainDB, double Q) {
        if (std::abs(gainDB) < 0.1f) return 1.0f;
        
        float gainLinear = juce::Decibels::decibelsToGain(gainDB);
        float fRatio = freq / centerFreq;
        float bandwidth = 1.0f / Q;
        float logFreq = std::log2(fRatio);
        
        // gaussian bell curve approximation
        float bellResponse = 1.0f + (gainLinear - 1.0f) *
                           std::exp(-(logFreq * logFreq) / (bandwidth * bandwidth * 0.18f));
        
        return bellResponse;
    };
    
    magnitude *= calculatePeakResponse(freq, chainSettings.peak1_freq, chainSettings.peak1_gain_db, chainSettings.peak1_q);
    magnitude *= calculatePeakResponse(freq, chainSettings.peak2_freq, chainSettings.peak2_gain_db, chainSettings.peak2_q);
    magnitude *= calculatePeakResponse(freq, chainSettings.peak3_freq, chainSettings.peak3_gain_db, chainSettings.peak3_q);
    
    // high cut response
    if (chainSettings.high_cut_freq > 20.0f)
    {
        int order = 2 * (chainSettings.high_cut_slope + 1);
        float normalizedFreq = chainSettings.high_cut_freq / freq;
        
        if (freq >= chainSettings.high_cut_freq) {
            magnitude *= std::pow(normalizedFreq, order);
        }
    }
    
    return magnitude;
}

juce::Array<float> KFINParametricEQ::getFrequencyResponseMagnitudes()
{
    juce::Array<float> magnitudes;
    const int numPoints = 512;
    const double sampleRate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    
    for (int i = 0; i < numPoints; i++)
    {
        double freq = 20.0 * std::pow(20000.0 / 20.0, static_cast<double>(i) / (numPoints - 1));
        float magnitude = calculateFilterMagnitudeAtFrequency(freq, sampleRate);
        magnitudes.add(magnitude);
    }
    
    return magnitudes;
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KFINParametricEQ();
}
