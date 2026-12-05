#include "fk/dsp/dynamics/MultibandCompressor.h"

#include <algorithm>
#include <cassert>

namespace fk::dsp::dynamics
{

void MultibandCompressor::prepare (double sampleRate) noexcept
{
    for (auto& splitter : splitters)
        splitter.prepare (sampleRate);

    for (auto& splitter : detectorSplitters)
        splitter.prepare (sampleRate);

    for (std::size_t band = 0; band < numBands; ++band)
    {
        compressors[band].prepare (sampleRate);
        setBand (band, bands[band]);
    }

    setCrossovers (crossovers);
    reset();
}

void MultibandCompressor::reset() noexcept
{
    for (auto& splitter : splitters)
        splitter.reset();

    for (auto& splitter : detectorSplitters)
        splitter.reset();

    for (auto& compressor : compressors)
        compressor.reset();
}

void MultibandCompressor::setCrossovers (const std::array<float, numBands - 1>& frequenciesHz) noexcept
{
    crossovers = frequenciesHz;

    for (auto& splitter : splitters)
        splitter.setCrossovers (crossovers);

    for (auto& splitter : detectorSplitters)
        splitter.setCrossovers (crossovers);
}

void MultibandCompressor::setBand (std::size_t index, const Band& settings) noexcept
{
    assert (index < numBands);
    bands[index] = settings;
    Compressor& compressor = compressors[index];
    compressor.setThresholdDb (settings.thresholdDb);
    compressor.setRatio (settings.bypass ? 1.0f : settings.ratio);
    compressor.setAttackMs (settings.attackMs);
    compressor.setReleaseMs (settings.releaseMs);
    compressor.setMakeupGainDb (settings.bypass ? 0.0f : settings.makeupDb);
}

void MultibandCompressor::process (std::span<float> left, std::span<float> right) noexcept
{
    process (left, right, left, right);
}

void MultibandCompressor::process (std::span<float> left,
                                   std::span<float> right,
                                   std::span<const float> detectLeft,
                                   std::span<const float> detectRight) noexcept
{
    assert (left.size() == right.size() && detectLeft.size() >= left.size() && detectRight.size() >= left.size());

    const bool external = detectLeft.data() != left.data() || detectRight.data() != right.data();
    const bool anySolo = std::ranges::any_of (bands, [] (const Band& band) { return band.solo; });

    using Block = std::array<float, chunkSize>;
    std::array<Block, numBands> bandLeft;
    std::array<Block, numBands> bandRight;
    std::array<Block, numBands> bandDetectLeft;
    std::array<Block, numBands> bandDetectRight;

    for (std::size_t position = 0; position < left.size(); position += chunkSize)
    {
        const std::size_t count = std::min (chunkSize, left.size() - position);

        for (std::size_t i = 0; i < count; ++i)
        {
            if (external)
            {
                const auto splitDetectLeft = detectorSplitters[0].processSample (detectLeft[position + i]);
                const auto splitDetectRight = detectorSplitters[1].processSample (detectRight[position + i]);

                for (std::size_t band = 0; band < numBands; ++band)
                {
                    bandDetectLeft[band][i] = splitDetectLeft[band];
                    bandDetectRight[band][i] = splitDetectRight[band];
                }
            }

            const auto splitLeft = splitters[0].processSample (left[position + i]);
            const auto splitRight = splitters[1].processSample (right[position + i]);

            for (std::size_t band = 0; band < numBands; ++band)
            {
                bandLeft[band][i] = splitLeft[band];
                bandRight[band][i] = splitRight[band];
            }
        }

        std::fill_n (left.begin() + static_cast<std::ptrdiff_t> (position), count, 0.0f);
        std::fill_n (right.begin() + static_cast<std::ptrdiff_t> (position), count, 0.0f);

        for (std::size_t band = 0; band < numBands; ++band)
        {
            const std::span<float> bandL { bandLeft[band].data(), count };
            const std::span<float> bandR { bandRight[band].data(), count };

            if (external)
                compressors[band].process (
                    bandL, bandR, { bandDetectLeft[band].data(), count }, { bandDetectRight[band].data(), count });
            else
                compressors[band].process (bandL, bandR);

            if (anySolo && ! bands[band].solo)
                continue;

            for (std::size_t i = 0; i < count; ++i)
            {
                left[position + i] += bandL[i];
                right[position + i] += bandR[i];
            }
        }
    }
}

float MultibandCompressor::getBandReductionDb (std::size_t index) const noexcept
{
    assert (index < numBands);
    return compressors[index].getCurrentGainReductionDb();
}

} // namespace fk::dsp::dynamics
