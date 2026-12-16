#pragma once

#include <atomic>
#include <memory>
#include <thread>

namespace juce { class StreamingSocket; }
namespace artemis::compressor { class CompressorMeterEngine; }

namespace artemis::compressor
{
class CompressorHttpServer final
{
public:
    explicit CompressorHttpServer (CompressorMeterEngine& engine);
    ~CompressorHttpServer();

private:
    CompressorMeterEngine& engine;
    std::unique_ptr<juce::StreamingSocket> listener;
    std::thread serverThread;
    std::atomic<bool> stopping { false };
};
}
