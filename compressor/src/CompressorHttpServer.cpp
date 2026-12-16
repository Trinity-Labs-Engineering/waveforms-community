#include "CompressorHttpServer.h"

#include "CompressorMeterEngine.h"

#include <juce_core/juce_core.h>

namespace artemis::compressor
{
namespace
{
std::string response (int status, const std::string& body)
{
    const auto label = status == 200 ? "OK" : status == 204 ? "No Content" : status == 400 ? "Bad Request" : "Not Found";
    return "HTTP/1.1 " + std::to_string (status) + " " + label + "\r\n"
        + "Content-Type: application/json\r\n"
        + "Access-Control-Allow-Origin: *\r\n"
        + "Access-Control-Allow-Methods: GET,POST,OPTIONS\r\n"
        + "Access-Control-Allow-Headers: Content-Type\r\n"
        + "Cache-Control: no-store\r\n"
        + "Connection: close\r\n"
        + "Content-Length: " + std::to_string (body.size()) + "\r\n\r\n" + body;
}

std::string frameJson (const Frame& frame)
{
    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty ("version", 1);
    root->setProperty ("sequence", static_cast<double> (frame.sequence));
    root->setProperty ("sample_rate", frame.sampleRate);
    root->setProperty ("block_samples", frame.blockSamples);
    root->setProperty ("input_level_db", frame.detectorLevelDb);
    root->setProperty ("output_level_db", frame.outputLevelDb);
    root->setProperty ("gain_reduction_db", frame.gainReductionDb);
    root->setProperty ("threshold_db", frame.parameters.thresholdDb);
    root->setProperty ("ratio", frame.parameters.ratio);
    root->setProperty ("knee_db", frame.parameters.kneeDb);
    root->setProperty ("attack_ms", frame.parameters.attackMs);
    root->setProperty ("release_ms", frame.parameters.releaseMs);
    return juce::JSON::toString (juce::var (root.release()), false).toStdString();
}

bool updateParameters (CompressorMeterEngine& engine, const std::string& requestText)
{
    const auto bodyOffset = requestText.find ("\r\n\r\n");
    if (bodyOffset == std::string::npos)
        return false;
    const auto parsed = juce::JSON::parse (juce::String::fromUTF8 (
        requestText.data() + bodyOffset + 4,
        static_cast<int> (requestText.size() - bodyOffset - 4)));
    auto* object = parsed.getDynamicObject();
    if (object == nullptr)
        return false;

    auto values = engine.getParameters();
    auto setFloat = [object] (const juce::Identifier& name, float& target)
    {
        if (object->hasProperty (name))
            target = static_cast<float> (object->getProperty (name));
    };
    setFloat ("threshold_db", values.thresholdDb);
    setFloat ("ratio", values.ratio);
    setFloat ("knee_db", values.kneeDb);
    setFloat ("attack_ms", values.attackMs);
    setFloat ("release_ms", values.releaseMs);
    engine.setParameters (values);
    return true;
}
}

CompressorHttpServer::CompressorHttpServer (CompressorMeterEngine& engineToUse)
    : engine (engineToUse), listener (std::make_unique<juce::StreamingSocket>())
{
    const auto host = juce::SystemStats::getEnvironmentVariable ("COMPRESSOR_HTTP_HOST", "127.0.0.1");
    const auto port = juce::SystemStats::getEnvironmentVariable ("COMPRESSOR_HTTP_PORT", "7717").getIntValue();
    if (listener->createListener (port, host))
    {
        serverThread = std::thread ([this]
        {
            while (! stopping.load())
            {
                std::unique_ptr<juce::StreamingSocket> client (listener->waitForNextConnection());
                if (! client || stopping.load()) continue;
                char requestBuffer[8192] {};
                if (client->waitUntilReady (true, 500) <= 0) continue;
                const auto bytes = client->read (requestBuffer, static_cast<int> (sizeof (requestBuffer) - 1), false);
                if (bytes <= 0) continue;
                const std::string requestText (requestBuffer, static_cast<std::size_t> (bytes));
                std::string payload;
                if (requestText.rfind ("OPTIONS ", 0) == 0)
                    payload = response (204, "");
                else if (requestText.rfind ("GET /compressor ", 0) == 0)
                    payload = response (200, frameJson (engine.snapshot()));
                else if (requestText.rfind ("POST /parameters ", 0) == 0)
                    payload = updateParameters (engine, requestText)
                        ? response (200, frameJson (engine.snapshot()))
                        : response (400, "{\"ok\":false,\"error\":\"invalid parameters\"}");
                else if (requestText.rfind ("GET /health ", 0) == 0)
                    payload = response (200, "{\"ok\":true,\"service\":\"artemis-compressor\"}");
                else
                    payload = response (404, "{\"ok\":false,\"error\":\"not found\"}");
                client->write (payload.data(), static_cast<int> (payload.size()));
            }
        });
    }
    else
    {
        juce::Logger::writeToLog ("Artemis Compressor: HTTP port is already in use; metering continues without telemetry.");
    }
}

CompressorHttpServer::~CompressorHttpServer()
{
    stopping.store (true);
    if (listener) listener->close();
    if (serverThread.joinable()) serverThread.join();
}
}
