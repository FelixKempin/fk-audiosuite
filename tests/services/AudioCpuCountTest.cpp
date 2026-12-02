#include "fk/engine/FkEngineBehaviour.h"

#include <catch2/catch_test_macros.hpp>

TEST_CASE ("Audio rechnet auf allen Kernen bis auf zwei, mindestens auf vier", "[engine][cpu]")
{
    using fk::engine::FkEngineBehaviour;

    CHECK (FkEngineBehaviour::audioCpuCountFor (16) == 14);
    CHECK (FkEngineBehaviour::audioCpuCountFor (12) == 10);
    CHECK (FkEngineBehaviour::audioCpuCountFor (8) == 6);
    CHECK (FkEngineBehaviour::audioCpuCountFor (6) == 4);
    CHECK (FkEngineBehaviour::audioCpuCountFor (5) == 4);
    CHECK (FkEngineBehaviour::audioCpuCountFor (4) == 4);

    // Weniger als vier Kerne: mehr als vorhanden geht nicht.
    CHECK (FkEngineBehaviour::audioCpuCountFor (3) == 3);
    CHECK (FkEngineBehaviour::audioCpuCountFor (2) == 2);
    CHECK (FkEngineBehaviour::audioCpuCountFor (1) == 1);
    CHECK (FkEngineBehaviour::audioCpuCountFor (0) == 1);

    CHECK (FkEngineBehaviour().getNumberOfCPUsToUseForAudio()
           == FkEngineBehaviour::audioCpuCountFor (juce::SystemStats::getNumCpus()));
}
