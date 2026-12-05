#include "fk/plugins/PluginCatalog.h"

#include "fk/plugins/ClipperProcessor.h"
#include "fk/plugins/CompressorProcessor.h"
#include "fk/plugins/DelayProcessor.h"
#include "fk/plugins/DistortionProcessor.h"
#include "fk/plugins/EqProcessor.h"
#include "fk/plugins/ExtraProcessors.h"
#include "fk/plugins/GainProcessor.h"
#include "fk/plugins/GateProcessor.h"
#include "fk/plugins/GraphicEqProcessor.h"
#include "fk/plugins/InternalPlugin.h"
#include "fk/plugins/LimiterProcessor.h"
#include "fk/plugins/MassProcessor.h"
#include "fk/plugins/MidiEffectProcessors.h"
#include "fk/plugins/ModulationProcessors.h"
#include "fk/plugins/MultibandCompressorProcessor.h"
#include "fk/plugins/ReverbProcessor.h"
#include "fk/plugins/SamplerProcessor.h"
#include "fk/plugins/StereoEnhancerProcessor.h"
#include "fk/plugins/SubtractiveSynthProcessor.h"
#include "fk/plugins/ToolProcessors.h"
#include "fk/plugins/TrimProcessor.h"
#include "fk/plugins/TubeCompressorProcessor.h"
#include "fk/plugins/TubeDelayProcessor.h"

#include <functional>

namespace fk::plugins
{

namespace
{
/// Ein Eintrag: Beschreibung plus Fabrikfunktion. Neue Plugins kommen nur hier dazu.
struct Entry
{
    InternalPlugin::Info info;
    std::function<std::unique_ptr<juce::AudioPluginInstance>()> create;
};

const std::vector<Entry>& entries()
{
    static const std::vector<Entry> table {
        { GainProcessor::info(), [] { return std::make_unique<GainProcessor>(); } },
        { EqProcessor::info(), [] { return std::make_unique<EqProcessor>(); } },
        { GraphicEqProcessor::info (10), [] { return std::make_unique<GraphicEqProcessor> (10); } },
        { GraphicEqProcessor::info (30), [] { return std::make_unique<GraphicEqProcessor> (30); } },
        { CompressorProcessor::info(), [] { return std::make_unique<CompressorProcessor>(); } },
        { TubeCompressorProcessor::info(), [] { return std::make_unique<TubeCompressorProcessor>(); } },
        { MultibandCompressorProcessor::info(), [] { return std::make_unique<MultibandCompressorProcessor>(); } },
        { LimiterProcessor::info(), [] { return std::make_unique<LimiterProcessor>(); } },
        { ClipperProcessor::info(), [] { return std::make_unique<ClipperProcessor>(); } },
        { MassProcessor::info(), [] { return std::make_unique<MassProcessor>(); } },
        { DistortionProcessor::info(), [] { return std::make_unique<DistortionProcessor>(); } },
        { GateProcessor::info(), [] { return std::make_unique<GateProcessor>(); } },
        { DelayProcessor::info(), [] { return std::make_unique<DelayProcessor>(); } },
        { TubeDelayProcessor::info(), [] { return std::make_unique<TubeDelayProcessor>(); } },
        { ReverbProcessor::info(), [] { return std::make_unique<ReverbProcessor>(); } },
        { ChorusProcessor::info(), [] { return std::make_unique<ChorusProcessor>(); } },
        { FlangerProcessor::info(), [] { return std::make_unique<FlangerProcessor>(); } },
        { PhaserProcessor::info(), [] { return std::make_unique<PhaserProcessor>(); } },
        { TremoloProcessor::info(), [] { return std::make_unique<TremoloProcessor>(); } },
        { AutoFilterProcessor::info(), [] { return std::make_unique<AutoFilterProcessor>(); } },
        { BitcrusherProcessor::info(), [] { return std::make_unique<BitcrusherProcessor>(); } },
        { DeEsserProcessor::info(), [] { return std::make_unique<DeEsserProcessor>(); } },
        { TransientShaperProcessor::info(), [] { return std::make_unique<TransientShaperProcessor>(); } },
        { TapeProcessor::info(), [] { return std::make_unique<TapeProcessor>(); } },
        { TunerProcessor::info(), [] { return std::make_unique<TunerProcessor>(); } },
        { MeterProcessor::info(), [] { return std::make_unique<MeterProcessor>(); } },
        { ExpanderProcessor::info(), [] { return std::make_unique<ExpanderProcessor>(); } },
        { DynamicEqProcessor::info(), [] { return std::make_unique<DynamicEqProcessor>(); } },
        { RotaryProcessor::info(), [] { return std::make_unique<RotaryProcessor>(); } },
        { PitchShifterProcessor::info(), [] { return std::make_unique<PitchShifterProcessor>(); } },
        { ChannelStripProcessor::info(), [] { return std::make_unique<ChannelStripProcessor>(); } },
        { ConvolutionReverbProcessor::info(), [] { return std::make_unique<ConvolutionReverbProcessor>(); } },
        { TestGeneratorProcessor::info(), [] { return std::make_unique<TestGeneratorProcessor>(); } },
        { StereoEnhancerProcessor::info(), [] { return std::make_unique<StereoEnhancerProcessor>(); } },
        { TrimProcessor::info(), [] { return std::make_unique<TrimProcessor>(); } }, // nur für den Kanalzug
        { SubtractiveSynthProcessor::info(), [] { return std::make_unique<SubtractiveSynthProcessor>(); } },
        { SamplerProcessor::info(), [] { return std::make_unique<SamplerProcessor>(); } },
        { TransposeProcessor::info(), [] { return std::make_unique<TransposeProcessor>(); } },
        { ChordProcessor::info(), [] { return std::make_unique<ChordProcessor>(); } },
        { ArpeggiatorProcessor::info(), [] { return std::make_unique<ArpeggiatorProcessor>(); } },
    };

    return table;
}
} // namespace

std::vector<juce::PluginDescription> PluginCatalog::getDescriptions()
{
    std::vector<juce::PluginDescription> descriptions;

    for (const auto& entry : entries())
        descriptions.push_back (InternalPlugin::makeDescription (entry.info));

    return descriptions;
}

std::unique_ptr<juce::AudioPluginInstance> PluginCatalog::createInstance (const juce::PluginDescription& description)
{
    if (! isInternal (description))
        return nullptr;

    for (const auto& entry : entries())
        if (entry.info.uniqueId == description.uniqueId)
            return entry.create();

    return nullptr;
}

bool PluginCatalog::isInternal (const juce::PluginDescription& description)
{
    return description.pluginFormatName == internalFormatName;
}

} // namespace fk::plugins
