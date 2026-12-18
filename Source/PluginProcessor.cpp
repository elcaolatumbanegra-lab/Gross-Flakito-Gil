#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String percentText (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
    float percentValue (const juce::String& t) { return t.getFloatValue() / 100.0f; }
    juce::String msText (float v, int) { return juce::String (v, v < 10.0f ? 1 : 0) + " ms"; }

    inline float readHermite (const float* buf, int len, int writePos, double delay)
    {
        double rp = (double) writePos - delay;
        while (rp < 0.0) rp += (double) len;
        int i1 = (int) rp;
        const float f = (float) (rp - (double) i1);
        i1 %= len;
        const int i0 = (i1 - 1 + len) % len, i2 = (i1 + 1) % len, i3 = (i1 + 2) % len;
        const float y0 = buf[i0], y1 = buf[i1], y2 = buf[i2], y3 = buf[i3];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
}

FlakitoProcessor::FlakitoProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pTimePreset_ = apvts.getRawParameterValue ("timePreset");
    pVolPreset_  = apvts.getRawParameterValue ("volPreset");
    pTimeSync_   = apvts.getRawParameterValue ("timeSync");
    pTimeAmount_ = apvts.getRawParameterValue ("timeAmount");
    pVolAmount_  = apvts.getRawParameterValue ("volAmount");
    pAtt_        = apvts.getRawParameterValue ("att");
    pRel_        = apvts.getRawParameterValue ("rel");
    pTns_        = apvts.getRawParameterValue ("tns");
    pHold_       = apvts.getRawParameterValue ("hold");
    pMix_        = apvts.getRawParameterValue ("mix");
    pOut_        = apvts.getRawParameterValue ("out");
}

FlakitoProcessor::APVTS::ParameterLayout FlakitoProcessor::createLayout()
{
    using namespace juce;
    APVTS::ParameterLayout layout;

    const int nT = (int) flakito::getTimePresets().size();
    const int nV = (int) flakito::getVolumePresets().size();

    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "timePreset", 1 }, "Time Preset", 0, nT - 1, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "volPreset",  1 }, "Volume Preset", 0, nV - 1, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "timeSync", 1 }, "Time Sync",
                    StringArray { "1/8 beat", "1/4 beat", "1/2 beat", "1 beat", "2 beats", "4 beats" }, 5));

    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction (percentText)
                                              .withValueFromStringFunction (percentValue);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "timeAmount", 1 }, "Time Amount",
                    NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "volAmount", 1 }, "Volume Amount",
                    NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f, pct));

    auto ms = AudioParameterFloatAttributes().withStringFromValueFunction (msText);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "att", 1 }, "Attack",
                    NormalisableRange<float> (0.1f, 500.0f, 0.01f, 0.35f), 2.0f, ms));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "rel", 1 }, "Release",
                    NormalisableRange<float> (0.1f, 1000.0f, 0.01f, 0.35f), 10.0f, ms));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "tns", 1 }, "Tension",
                    NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "hold", 1 }, "Hold", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
                    NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f, pct));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, "Output",
                    NormalisableRange<float> (-24.0f, 12.0f, 0.01f), 0.0f,
                    AudioParameterFloatAttributes().withLabel ("dB")));
    return layout;
}

void FlakitoProcessor::prepareToPlay (double sampleRate, int)
{
    sampleRate_ = sampleRate;
    bufLen_ = (int) (sampleRate * 16.0) + 16;           // 16 s: cubre 4 beats x 1.9 a 40 BPM
    for (auto& b : delayBuf_) b.assign ((size_t) bufLen_, 0.0f);
    writePos_ = 0;
    delaySm_ = 0.0;
    env_ = 1.0f;
    freeRunPpq_ = 0.0;
    lastTPhase_ = lastVPhase_ = 0.0;
}

bool FlakitoProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& out = l.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && out == l.getMainInputChannelSet();
}

void FlakitoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh      = juce::jmin (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();
    for (int ch = numCh; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
    if (bufLen_ == 0 || numCh == 0) return;

    // ---- Transporte del host ------------------------------------------------
    double bpm = 120.0, ppq = 0.0;
    bool hostPpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 999.0, *b);
            if (pos->getIsPlaying())
                if (auto p = pos->getPpqPosition()) { ppq = *p; hostPpq = true; }
        }
    if (! hostPpq) ppq = freeRunPpq_;                    // host detenido: reloj interno

    // ---- Parametros ---------------------------------------------------------
    const auto& tPresets = flakito::getTimePresets();
    const auto& vPresets = flakito::getVolumePresets();
    const auto& tCurve = tPresets[(size_t) juce::jlimit (0, (int) tPresets.size() - 1, (int) pTimePreset_->load())].curve;
    const auto& vPre   = vPresets[(size_t) juce::jlimit (0, (int) vPresets.size() - 1, (int) pVolPreset_->load())];

    const double syncBeats  = flakito::syncBeatsTable()[(size_t) juce::jlimit (0, 5, (int) pTimeSync_->load())];
    const double vCycle     = (double) vPre.cycleBeats;
    const double timeAmount = pTimeAmount_->load();
    const float  volAmount  = pVolAmount_->load();
    const bool   hold       = pHold_->load() > 0.5f;
    const float  mix        = pMix_->load();
    const float  outGain    = juce::Decibels::decibelsToGain (pOut_->load());
    const float  tnsExp     = std::pow (2.0f, pTns_->load() * 2.0f);        // 0.25 .. 4

    const double sr          = sampleRate_;
    const double beatSamples = 60.0 / bpm * sr;
    const double ppqPerSamp  = bpm / (60.0 * sr);
    const double delayCoef   = 1.0 - std::exp (-1.0 / (0.0015 * sr));        // 1.5 ms anti-click
    const float  attCoef     = 1.0f - std::exp (-1.0f / (0.001f * pAtt_->load() * (float) sr));
    const float  relCoef     = 1.0f - std::exp (-1.0f / (0.001f * pRel_->load() * (float) sr));
    const double maxDelay    = (double) bufLen_ - 8.0;

    float* data[2] = { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };

    for (int i = 0; i < numSamples; ++i)
    {
        const double ppqS = ppq + (double) i * ppqPerSamp;
        if (! hold)
        {
            lastTPhase_ = flakito::frac (ppqS / syncBeats);
            lastVPhase_ = flakito::frac (ppqS / vCycle);
        }

        // TIME: retardo objetivo en muestras
        double targetDelay = (double) flakito::lookup (tCurve, lastTPhase_) * syncBeats * beatSamples * timeAmount;
        targetDelay = juce::jlimit (0.0, maxDelay, targetDelay);
        delaySm_ += delayCoef * (targetDelay - delaySm_);
        if (targetDelay < 1.0e-6 && delaySm_ < 1.0e-4) delaySm_ = 0.0;

        // VOLUME: ganancia objetivo con tension y cantidad, luego ATT/REL
        float g = flakito::lookup (vPre.curve, lastVPhase_);
        g = std::pow (juce::jmax (g, 0.0f), tnsExp);
        const float target = 1.0f + volAmount * (g - 1.0f);
        env_ += (target > env_ ? attCoef : relCoef) * (target - env_);

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float dry = data[ch][i];
            float* line = delayBuf_[ch].data();
            line[writePos_] = dry;
            const float wet = readHermite (line, bufLen_, writePos_, delaySm_) * env_;
            data[ch][i] = (dry * (1.0f - mix) + wet * mix) * outGain;
        }
        if (++writePos_ >= bufLen_) writePos_ = 0;
    }

    freeRunPpq_ = ppq + (double) numSamples * ppqPerSamp;
    uiTimePhase.store ((float) lastTPhase_);
    uiVolPhase.store ((float) lastVPhase_);
    uiGain.store (env_);
}

juce::AudioProcessorEditor* FlakitoProcessor::createEditor() { return new FlakitoEditor (*this); }

void FlakitoProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void FlakitoProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FlakitoProcessor(); }
