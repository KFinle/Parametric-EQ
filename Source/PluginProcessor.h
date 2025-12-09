/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

enum Slope
{
    SLOPE_12,
    SLOPE_24,
    SLOPE_36,
    SLOPE_48,
};


// plugin parameters
struct ChainSettings
{
    float peak1_freq { 0 }, peak1_gain_db { 0 }, peak1_q { 1.f};
    float peak2_freq { 0 }, peak2_gain_db { 0 }, peak2_q { 1.f};
    float peak3_freq { 0 }, peak3_gain_db { 0 }, peak3_q { 1.f};
    float low_cut_freq { 0 }, high_cut_freq { 0 };
    int low_cut_slope { Slope::SLOPE_12 }, high_cut_slope { Slope::SLOPE_12 };
};

ChainSettings getChainSettings(juce::AudioProcessorValueTreeState& apvts);
//==============================================================================
/**
*/
class KFINParametricEQ  : public juce::AudioProcessor
{
public:
    //==============================================================================
    KFINParametricEQ();
    ~KFINParametricEQ() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

#ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
#endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts {*this, nullptr, "Parameters", createParameterLayout()};
    juce::Array<float> getFrequencyResponseMagnitudes();

private:

    using Filter = juce::dsp::IIR::Filter<float>;

    using CutFilter = juce::dsp::ProcessorChain<Filter, Filter, Filter, Filter>;

    using MonoChain = juce::dsp::ProcessorChain<CutFilter, Filter, Filter, Filter, CutFilter>;

    MonoChain left_chain, right_chain;

    // order of audio chain
    enum ChainPositions
    {
        LowCut,
        Peak1,
        Peak2,
        Peak3,
        HiCut
    };


    void updatePeakFilter(const ChainSettings& chain_settings);

    using Coefficients = Filter::CoefficientsPtr;
    static void updateCoefficients(Coefficients& old, const Coefficients& replace);

    // update cut filter coefficients and set bypassed
    template<int Index, typename ChainType, typename CoefficientType>
    void update(ChainType& chain, const CoefficientType& coefficients)
    {
        updateCoefficients(chain.template get<Index>().coefficients, coefficients[Index]);
        chain.template setBypassed<Index>(false);
    }


    // update low cut filter based on slope
    template<typename ChainType, typename CoefficientType>
    void updateCutFilter(ChainType& chain, const CoefficientType& coefficients, const int& slope)
    {

        // setup low cut channel
        chain.template setBypassed<0>(true);
        chain.template setBypassed<1>(true);
        chain.template setBypassed<2>(true);
        chain.template setBypassed<3>(true);

        switch (slope)
        {
            case SLOPE_48:
                {
                    update<3>(chain, coefficients);
                }

            case SLOPE_36:
                {
                    update<2>(chain, coefficients);
                }

            case SLOPE_24:
                {
                    update<1>(chain, coefficients);
                }

            case SLOPE_12:
                {
                    update<0>(chain, coefficients);
                }
        }
    }

    void updateLowCutFilters(const ChainSettings& chain_settings);
    void updateHighCutFilters(const ChainSettings& chain_settings);
    void updateFilters();

    // for visualization
    //float calculateFilterMagnitudeAtFrequency(double freq, double sampleRate);
    float calculatePeakResponse(double freq, double center, double gainDB, double Q);
    float calculateFilterMagnitudeAtFrequency(double freq, double sampleRate);

    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KFINParametricEQ)
};
