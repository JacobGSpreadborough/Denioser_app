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

float* floatSamplesL = (float*)malloc(sizeof(float) * 480);
float* floatSamplesR = (float*)malloc(sizeof(float) * 480);

DenoiseState *stL;
DenoiseState *stR;

int32_t recordingDeviceID = oboe::kUnspecified;
int32_t playbackDeviceID = oboe::kUnspecified;
int recorderChannelCount = 2;
int playbackChannelCount = 1;
float leftLevel = 1;
float rightLevel = 1;

class RecorderCallback: public oboe::AudioStreamDataCallback {
public:

    oboe::DataCallbackResult onAudioReady( oboe::AudioStream *oboeStream, void *audioData, int32_t numFrames) override {
        // scale up and divide into L and R
        auto* floatSamples = (float*)audioData;
        if(recorderChannelCount == 2) {
            for (int i = 0; i < numFrames; i++) {
                floatSamplesL[i] = floatSamples[i * 2] * 32768 * leftLevel;
                floatSamplesR[i] = floatSamples[i * 2 + 1] * 32768 * rightLevel;
            }

            rnnoise_process_frame(stL, floatSamplesL, floatSamplesL);
            rnnoise_process_frame(stR, floatSamplesR, floatSamplesR);

            // re-interleave for stereo output
            if(playbackChannelCount == 2) {
                for (int i = 0; i < numFrames; i++) {
                    floatSamples[i * 2] = floatSamplesL[i] / 32768.0f;
                    floatSamples[i * 2 + 1] = floatSamplesR[i] / 32768.0f;
                }

            //average for mono output
            } else if (playbackChannelCount == 1) {
                for(int i = 0; i < numFrames; i++) {
                    floatSamples[i] = (floatSamplesL[i]/32768 + floatSamplesR[i]/32768) * 0.5f;
                }
            }

        } else if (recorderChannelCount == 1) {
            // just process the buffer for mono in mono out
            if(playbackChannelCount == 1) {
                for(int i=0;i<numFrames;i++) {
                    floatSamples[i] *= 32768;
                }
                rnnoise_process_frame(stL, (float*)audioData, (float*)audioData);
                for(int i=0;i<numFrames;i++) {
                    floatSamples[i] /= 32768;
                }

            // floatSamples will be half the size of the data we need to write to the circular buffer
            // could allocate more memory on the heap
            // could also interleave and write to buffer twice for each half of audio
            } else if (playbackChannelCount == 2) {
                for(int i=0;i<numFrames;i++) {
                    floatSamples[i] *= 32768;
                }
                rnnoise_process_frame(stL, (float*)audioData, (float*)audioData);
                for(int i = 0; i < numFrames; i++) {
                    // TODO: implement mono input -> stereo output
                }
            }
        }
        // write to circular buffer
        // numFrames is always 480, and bytes per frame is defined by the output channel count
        // so this should just work out
        int32_t result = gCircularBuffer->write(floatSamples, numFrames);
        if(result != WINDOW_SIZE) {
            __android_log_print(ANDROID_LOG_WARN,
                                "Bad Window Size",
                                "Frames Written: %d",
                                result);
        }
        gCircularBuffer->setWriteCounter(gCircularBuffer->getWriteCounter() + WINDOW_SIZE);

        return oboe::DataCallbackResult::Continue;
    }
}recorderCallback;

class PlaybackCallback: public oboe::AudioStreamDataCallback {
    oboe::DataCallbackResult onAudioReady(oboe::AudioStream *oboeStream, void *audioData, int32_t numFrames) override {
        // read from buffer into output stream
        // numFrames should always be 480
        int32_t result = gCircularBuffer->readNow(audioData, numFrames);
        if(result != WINDOW_SIZE) {
            __android_log_print(ANDROID_LOG_WARN,
                                "Bad Window Size",
                                "Frames read: %d",
                                result);
        }
        gCircularBuffer->setReadCounter(gCircularBuffer->getReadCounter() + 480);

        return oboe::DataCallbackResult::Continue;
    }
}playbackCallback;

class AudioEngine {
public:

    int32_t startPlayback() {
        std::lock_guard<std::mutex> lock(playerLock);
        AudioStreamBuilder outputBuilder;
        Result result = outputBuilder.setSharingMode(SharingMode::Exclusive)
                ->setPerformanceMode(PerformanceMode::LowLatency)
                ->setChannelCount(playbackChannelCount)
                ->setSampleRate(SAMPLE_RATE)
                ->setSampleRateConversionQuality(SampleRateConversionQuality::Medium)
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
        Result result = inputBuilder.setSharingMode(SharingMode::Exclusive)
                ->setPerformanceMode(PerformanceMode::LowLatency)
                ->setChannelCount(recorderChannelCount)
                ->setSampleRate(SAMPLE_RATE)
                ->setSampleRateConversionQuality(SampleRateConversionQuality::Medium)
                ->setFormat(AudioFormat::Float)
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
    // circular buffer needs to accommodate for playback channels, recorder callback does processing
    // and averaging before data gets to circular buffer
    gCircularBuffer = std::make_unique<oboe::FifoBuffer>(playbackChannelCount * sizeof(float), 48000);

    // create 2 models for L&R if input has 2 channels
    // reset to default mono input if a bad channelCount is supplied
    switch (recorderChannelCount) {
        case 1:
            stL = rnnoise_create(nullptr);
            break;
        case 2:
            stL = rnnoise_create(nullptr);
            stR = rnnoise_create(nullptr);
            break;
        default:
            stL = rnnoise_create(nullptr);
            recorderChannelCount = 1;
    }
    engine.startRecorder();
    engine.startPlayback();
    return nullptr;
}
extern "C"
JNIEXPORT jobject JNICALL
Java_com_example_denoiser_MainActivity_stopPlayback(JNIEnv *env, jobject thiz) {
    engine.stopPlayback();
    engine.stopRecorder();
    rnnoise_destroy(stL);
    rnnoise_destroy(stR);
    return nullptr;
}
extern "C"
JNIEXPORT jobject JNICALL
Java_com_example_denoiser_MainActivity_setPlaybackBalance(JNIEnv *env, jobject thiz,
                                                          jfloat balance) {
    if(balance < 0) rightLevel = 1 + balance;
    if(balance > 0) leftLevel = 1 - balance;
    return nullptr;
}
extern "C"
JNIEXPORT jobject JNICALL
Java_com_example_denoiser_MainActivity_setRecordingDeviceID(JNIEnv *env, jobject thiz, jint id, jint jchannelCount) {
    recorderChannelCount = jchannelCount;
    recordingDeviceID = id;
    return nullptr;
}
extern "C"
JNIEXPORT jobject JNICALL
Java_com_example_denoiser_MainActivity_setPlaybackDeviceID(JNIEnv *env, jobject thiz, jint id, jint jchannelCount) {
    // TODO: for now playback is mono.
    //playbackChannelCount = jchannelCount;
    playbackDeviceID = id;
    return nullptr;
}