#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <thread>

namespace juce { class StreamingSocket; }
namespace artemis::spectrum { class SpectrumEngine; }

namespace artemis::spectrum
{
class SpectrumHttpServer final
{
public:
    explicit SpectrumHttpServer (SpectrumEngine& engine);
    ~SpectrumHttpServer();

private:
    SpectrumEngine& engine;
    std::unique_ptr<juce::StreamingSocket> listener;
    std::thread serverThread;
    std::atomic<bool> stopping { false };
};
}
