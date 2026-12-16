#include "SpectrumHttpServer.h"

#include "SpectrumEngine.h"

#include <juce_core/juce_core.h>

namespace artemis::spectrum
{
namespace
{
std::string response (int status, const std::string& body)
{
    const auto label = status == 200 ? "OK" : status == 204 ? "No Content" : "Not Found";
    return "HTTP/1.1 " + std::to_string (status) + " " + label + "\r\n"
        + "Content-Type: application/json\r\n"
        + "Access-Control-Allow-Origin: *\r\n"
        + "Access-Control-Allow-Methods: GET,OPTIONS\r\n"
        + "Cache-Control: no-store\r\n"
        + "Connection: close\r\n"
        + "Content-Length: " + std::to_string (body.size()) + "\r\n\r\n" + body;
}

std::string frameJson (const Frame& frame)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty ("version", 2);
    root->setProperty ("sequence", static_cast<double> (frame.sequence));
    root->setProperty ("sample_rate", frame.sampleRate);
    root->setProperty ("fft_size", fftSize);
    root->setProperty ("min_frequency", minimumFrequency);
    root->setProperty ("max_frequency", maximumFrequency);
    juce::Array<juce::var> frequencies;
    juce::Array<juce::var> leftMagnitudes;
    juce::Array<juce::var> rightMagnitudes;
    for (auto value : frame.frequencies) frequencies.add (value);
    for (auto value : frame.left.magnitudesDb) leftMagnitudes.add (value);
    for (auto value : frame.right.magnitudesDb) rightMagnitudes.add (value);
    root->setProperty ("frequencies", frequencies);
    root->setProperty ("left_magnitudes_db", leftMagnitudes);
    root->setProperty ("right_magnitudes_db", rightMagnitudes);
    root->setProperty ("left_peak_frequency_hz", frame.left.peakFrequencyHz);
    root->setProperty ("left_peak_db", frame.left.peakDb);
    root->setProperty ("right_peak_frequency_hz", frame.right.peakFrequencyHz);
    root->setProperty ("right_peak_db", frame.right.peakDb);
    return juce::JSON::toString (juce::var (root.release()), false).toStdString();
}
}

SpectrumHttpServer::SpectrumHttpServer (SpectrumEngine& engineToUse)
    : engine (engineToUse), listener (std::make_unique<juce::StreamingSocket>())
{
    const auto host = juce::SystemStats::getEnvironmentVariable ("SPECTRUM_HTTP_HOST", "127.0.0.1");
    const auto port = juce::SystemStats::getEnvironmentVariable ("SPECTRUM_HTTP_PORT", "7716").getIntValue();
    if (listener->createListener (port, host))
    {
        serverThread = std::thread ([this]
        {
            while (! stopping.load())
            {
                std::unique_ptr<juce::StreamingSocket> client (listener->waitForNextConnection());
                if (! client || stopping.load()) continue;
                char requestBuffer[4096] {};
                if (client->waitUntilReady (true, 500) <= 0) continue;
                const auto bytes = client->read (requestBuffer, static_cast<int> (sizeof (requestBuffer) - 1), false);
                if (bytes <= 0) continue;
                const std::string requestText (requestBuffer, static_cast<std::size_t> (bytes));
                std::string payload;
                if (requestText.rfind ("OPTIONS ", 0) == 0)
                    payload = response (204, "");
                else if (requestText.rfind ("GET /spectrum ", 0) == 0)
                    payload = response (200, frameJson (engine.snapshot()));
                else if (requestText.rfind ("GET /health ", 0) == 0)
                    payload = response (200, "{\"ok\":true,\"service\":\"artemis-spectrum\"}");
                else
                    payload = response (404, "{\"ok\":false,\"error\":\"not found\"}");
                client->write (payload.data(), static_cast<int> (payload.size()));
            }
        });
    }
    else
    {
        juce::Logger::writeToLog ("Artemis Spectrum: HTTP port is already in use; analysis continues without this instance serving telemetry.");
    }
}

SpectrumHttpServer::~SpectrumHttpServer()
{
    stopping.store (true);
    if (listener) listener->close();
    if (serverThread.joinable()) serverThread.join();
}
}
