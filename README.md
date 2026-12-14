# Denoiser app Bluetooth Input Implementation 

This version allows for the use of a set of bluetooth headphones, with the audio being captured and played back by the headphone mics and speakers. 

The bluetooth device MUST be connected before launching the application, and the user should wait for a few seconds after startup before starting playback.

The latency introduced by BT connection and the limited range of headphone mics makes it practically useless.

denoising is done using [rnnoise](https://github.com/xiph/rnnoise)
