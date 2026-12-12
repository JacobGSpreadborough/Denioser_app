//
// Created by Admin on 12/7/2026.
//

#include <oboe/Oboe.h>
#include <jni.h>
#include <android/log.h>
#include <algorithm>
#include "include/rnnoise.h"

#define WINDOW_SIZE 480
#define SAMPLE_RATE 48000

using namespace oboe;

// 4 bytes per float, 1 float per channel
static std::unique_ptr<oboe::FifoBuffer> gCircularBuffer;

DenoiseState *st;

int32_t recordingDeviceID = oboe::kUnspecified;
int32_t playbackDeviceID = oboe::kUnspecified;

bool noiseReductionEnabled = true;

class RecorderCallback: public oboe::AudioStreamDataCallback {
public:
    oboe::DataCallbackResult onAudioReady( oboe::AudioStream *oboeStream, void *audioData, int32_t numFrames) override {

        if(noiseReductionEnabled) {
            auto *floatSamples = (float *) audioData;
            for (int i = 0; i < numFrames; i++) {
                floatSamples[i] *= 32768;
            }
            rnnoise_process_frame(st, (float *) audioData, (float *) audioData);
            for (int i = 0; i < numFrames; i++) {
                floatSamples[i] /= 32768;
            }
        }

        int32_t result = gCircularBuffer->write(audioData, numFrames);
        if(result != WINDOW_SIZE) {
            __android_log_print(ANDROID_LOG_INFO,
                                "Recorder Callback",
                                "Frames received: %d Frames Written: %d",
                                numFrames, result);
        }
        //gCircularBuffer->setWriteCounter(gCircularBuffer->getWriteCounter() + WINDOW_SIZE);

        return oboe::DataCallbackResult::Continue;
    }
}recorderCallback;

class PlaybackCallback: public oboe::AudioStreamDataCallback {
    oboe::DataCallbackResult onAudioReady(oboe::AudioStream *oboeStream, void *audioData, int32_t numFrames) override {
        // read from buffer into output stream
        int32_t result = gCircularBuffer->readNow(audioData, numFrames);
        if(result != WINDOW_SIZE) {
            __android_log_print(ANDROID_LOG_INFO,
                                "Playback Callback",
                                "Frames delivered: %d Frames written: %d",
                                numFrames,
                                result);
        }
        //gCircularBuffer->setReadCounter(gCircularBuffer->getReadCounter() + 480);

        return oboe::DataCallbackResult::Continue;
    }
}playbackCallback;

class AudioEngine {
public:

    int32_t startPlayback() {
        std::lock_guard<std::mutex> lock(playerLock);
        AudioStreamBuilder outputBuilder;
        Result result = outputBuilder.setSharingMode(SharingMode::Shared)
                ->setPerformanceMode(PerformanceMode::LowLatency)
                ->setContentType(oboe::ContentType::Speech)
                ->setUsage(oboe::Usage::VoiceCommunication)
                ->setInputPreset(oboe::InputPreset::VoiceCommunication)
                ->setChannelCount(1)
                ->setSampleRate(SAMPLE_RATE)
                ->setSampleRateConversionQuality(SampleRateConversionQuality::High)
                ->setFormatConversionAllowed(true)
                ->setFormat(AudioFormat::Float)
                ->setDirection(Direction::Output)
                ->setDataCallback(&playbackCallback)
                ->setFramesPerCallback(WINDOW_SIZE)
                ->setDeviceId(playbackDeviceID)
                ->openStream(playerStream);
        if (result != Result::OK) {
            __android_log_print(ANDROID_LOG_ERROR,
                                "PlaybackEngine",
                                "Error opening engine %s",
                                convertToText(result));
            return (int32_t) result;
        }
        result = playerStream->requestStart();
        return (int32_t) result;
    }

    void stopPlayback() {
        std::__ndk1::lock_guard<std::mutex> lock(playerLock);
        if (playerStream) {
            playerStream->stop();
            playerStream->close();
            playerStream.reset();
        }
    }
    int32_t startRecorder() {
        std::lock_guard<std::mutex> lock(recorderLock);
        AudioStreamBuilder inputBuilder;
        Result result = inputBuilder.setSharingMode(SharingMode::Shared)
                ->setPerformanceMode(PerformanceMode::LowLatency)
                ->setContentType(oboe::ContentType::Speech)
                ->setUsage(oboe::Usage::VoiceCommunication)
                ->setInputPreset(oboe::InputPreset::VoiceCommunication)
                ->setChannelCount(1)
                ->setSampleRate(SAMPLE_RATE)
                ->setSampleRateConversionQuality(SampleRateConversionQuality::High)
                ->setFormat(AudioFormat::Float)
                ->setFormatConversionAllowed(true)
                ->setDirection(Direction::Input)
                ->setDataCallback(&recorderCallback)
                ->setFramesPerCallback(WINDOW_SIZE)
                ->setDeviceId(recordingDeviceID)
                ->openStream(recorderStream);
        if (result != Result::OK) {
            __android_log_print(ANDROID_LOG_ERROR,
                                "PlaybackEngine",
                                "Error opening recorder %s",
                                convertToText(result));
            return (int32_t) result;
        }

        result = recorderStream->requestStart();
        return (int32_t) result;
    }

    void stopRecorder() {
        std::__ndk1::lock_guard<std::mutex> lock(recorderLock);
        if (recorderStream) {
            recorderStream->stop();
            recorderStream->close();
            recorderStream.reset();
        }
    }

private:
    std::mutex         playerLock;
    std::shared_ptr<oboe::AudioStream> playerStream;
    std::mutex         recorderLock;
    std::shared_ptr<oboe::AudioStream> recorderStream;
}engine;

extern "C"
JNIEXPORT jobject JNICALL
Java_com_example_denoiser_MainActivity_startPlayback(JNIEnv *env, jobject thiz) {
    // audio is mono over BT
    gCircularBuffer = std::make_unique<oboe::FifoBuffer>(4, 48000);
    st = rnnoise_create(nullptr);
    engine.startRecorder();
    engine.startPlayback();
    return nullptr;
}
extern "C"
JNIEXPORT jobject JNICALL
Java_com_example_denoiser_MainActivity_stopPlayback(JNIEnv *env, jobject thiz) {
    engine.stopPlayback();
    engine.stopRecorder();
    rnnoise_destroy(st);
    return nullptr;
}
extern "C"
JNIEXPORT jobject JNICALL
Java_com_example_denoiser_MainActivity_setNoiseReductionEnabled(JNIEnv *env, jobject thiz,
                                                                jboolean enabled) {
    noiseReductionEnabled = enabled;
    return nullptr;
}