uint8 AudioDevice::contextInitialized;
oboe::Result AudioDevice::status = oboe::Result::OK;
oboe::AudioStream *AudioDevice::stream;
pthread_mutex_t AudioDevice::mutex;

// REAL LINE I WROTE
AudioDevice *AudioDevice::audioDevice;

// sonicmania-mobile: the stream is watched from the engine thread (FrameInit). A start that failed, an error that closed the
// stream (any error, not only a disconnect) or a stream that stopped calling back (started but silent) reopens it there.
#include <atomic>
#include <time.h>
#include <android/log.h>
#define SM_AUDIO_LOG(...) __android_log_print(ANDROID_LOG_INFO, "ManiaAudio", __VA_ARGS__)
static std::atomic<int64_t> smLastCallback{ 0 };
static std::atomic<bool> smRestart{ false };
static int64_t smLastRestart = 0;
static int64_t SM_NowNs()
{
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000000LL + t.tv_nsec;
}
static void SM_StartStream(oboe::AudioStream *s)
{
    smLastCallback = SM_NowNs();
    oboe::Result r = s->requestStart();
    if (r != oboe::Result::OK) {
        SM_AUDIO_LOG("Oboe: Failed to start stream: (%s)", oboe::convertToText(r));
        smRestart = true;
    }
}

bool AudioDevice::createStream() {
    oboe::AudioStreamBuilder builder;

    builder.setSampleRate(AUDIO_FREQUENCY)
            ->setFormat(oboe::AudioFormat::Float)
            ->setChannelCount(AUDIO_CHANNELS)
            ->setBufferCapacityInFrames(MIX_BUFFER_SIZE)
            ->setPerformanceMode(oboe::PerformanceMode::LowLatency)
            ->setDataCallback(audioDevice)
            ->setErrorCallback(audioDevice);

    oboe::Result result = builder.openStream(&stream);
    if (result != oboe::Result::OK) {
        PrintLog(PRINT_NORMAL, "Oboe: Failed to open stream: (%s)", convertToText(result));
        return false;
    }
    return true;
}

bool AudioDevice::shutdownStream() {
    if (stream->getState() != oboe::StreamState::Closed) {
        stream->stop();
        oboe::Result result = stream->close();
        if (result != oboe::Result::OK) {
            PrintLog(PRINT_NORMAL, "Oboe: Failed to shutdown stream: (%s)", convertToText(result));
            return false;
        }
    }
    return true;
}

bool32 AudioDevice::Init()
{
    if (!contextInitialized) {
        contextInitialized = true;
        InitAudioChannels();
        audioDevice = new AudioDevice();
    }

    if (!createStream())
        return false;

    SM_AUDIO_LOG("Oboe: stream opened (%s, %d Hz)", oboe::convertToText(stream->getAudioApi()), stream->getSampleRate());
    SM_StartStream(stream);
    return true;
}

void AudioDevice::InitAudioChannels()
{
    pthread_mutex_init(&mutex, NULL);

    AudioDeviceBase::InitAudioChannels();
}

oboe::DataCallbackResult AudioDevice::onAudioReady(oboe::AudioStream *s, void *data, int32 len)
{
    if (s != stream)
        return oboe::DataCallbackResult::Stop;

    smLastCallback = SM_NowNs();
    LockAudioDevice();
    AudioDevice::ProcessAudioMixing(data, len * AUDIO_CHANNELS);
    UnlockAudioDevice();

    return oboe::DataCallbackResult::Continue;
}

void AudioDevice::onErrorAfterClose(oboe::AudioStream *s, oboe::Result error) {
    // the engine thread opens a new stream (FrameInit), whatever closed this one
    SM_AUDIO_LOG("Oboe: stream closed: (%s)", oboe::convertToText(error));
    if (s == stream)
        smRestart = true;
}

void AudioDevice::Release()
{
    LockAudioDevice();
    shutdownStream();
    UnlockAudioDevice();
    AudioDeviceBase::Release();
    pthread_mutex_destroy(&mutex);
    delete audioDevice;
};

void AudioDevice::FrameInit()
{
    if (!stream)
        return;
    int64_t now  = SM_NowNs();
    bool restart = smRestart;
    if (!restart) {
        oboe::StreamState st = stream->getState();
        if (st == oboe::StreamState::Started || st == oboe::StreamState::Starting)
            restart = !(engine.focusState & 1) && now - smLastCallback > 1500000000LL; // in focus and started, but no callback for 1.5 s
        else
            restart = st == oboe::StreamState::Disconnected || st == oboe::StreamState::Closed || st == oboe::StreamState::Stopped
                      || st == oboe::StreamState::Paused || st == oboe::StreamState::Uninitialized;
    }
    if (!restart || now - smLastRestart < 1000000000LL)
        return;
    smLastRestart = now;
    smRestart     = false;
    SM_AUDIO_LOG("Oboe: reopening the stream (state %s)", oboe::convertToText(stream->getState()));
    // not under the audio lock: stopping waits for a callback that may be waiting for it
    oboe::AudioStream *old = stream;
    if (old->getState() != oboe::StreamState::Closed) {
        old->stop();
        old->close();
    }
    if (createStream()) {
        SM_StartStream(stream);
    }
    else {
        stream    = old; // closed: tried again in a second
        smRestart = true;
    }
};

void AudioDevice::HandleStreamLoad(ChannelInfo *channel, bool32 async)
{
    if (async) {
        pthread_t loadThread;
        pthread_create(&loadThread, NULL, LoadStreamASync, channel);
    }
    else
        LoadStream(channel);
};