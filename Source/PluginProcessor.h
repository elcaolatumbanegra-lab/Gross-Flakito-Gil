#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>
#include "Presets.h"

class FlakitoProcessor : public juce::AudioProcessor
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    FlakitoProcessor();
    ~FlakitoProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static APVTS::ParameterLayout createLayout();
    APVTS apvts;

    // Lecturas para la interfaz (hilo de audio -> GUI)
    std::atomic<float> uiTimePhase { 0.0f }, uiVolPhase { 0.0f }, uiGain { 1.0f };

private:
    double sampleRate_ = 44100.0;
    int    bufLen_     = 0;
    int    writePos_   = 0;
    std::vector<float> delayBuf_[2];

    double delaySm_    = 0.0;   // retardo suavizado (muestras)
    float  env_        = 1.0f;  // ganancia suavizada
    double freeRunPpq_ = 0.0;   // reloj interno cuando el host esta detenido
    double lastTPhase_ = 0.0, lastVPhase_ = 0.0;

    std::atomic<float> *pTimePreset_, *pVolPreset_, *pTimeSync_, *pTimeAmount_, *pVolAmount_,
                       *pAtt_, *pRel_, *pTns_, *pHold_, *pMix_, *pOut_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FlakitoProcessor)
};
