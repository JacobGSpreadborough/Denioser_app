package com.example.denoiser

import android.Manifest
import android.content.pm.PackageManager
import android.media.AudioDeviceInfo
import android.media.AudioManager
import android.os.Bundle
import android.util.Log
import android.view.View
import android.widget.AdapterView
import android.widget.Button
import androidx.appcompat.app.AppCompatActivity
import androidx.core.app.ActivityCompat
import com.example.denoiser.databinding.ActivityMainBinding
import com.google.android.material.slider.Slider


class MainActivity : AppCompatActivity() {
    private lateinit var binding: ActivityMainBinding

    private lateinit var startButton: Button
    private lateinit var stopButton: Button
    private lateinit var balanceSlider: Slider
    private lateinit var recordingDeviceSpinner: AudioDeviceSpinner
    private lateinit var playbackDeviceSpinner: AudioDeviceSpinner

    private var recordingDeviceSelected: Boolean = false
    private var playbackDeviceSelected: Boolean = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        binding = ActivityMainBinding.inflate(layoutInflater)
        setContentView(binding.root)

        startButton = findViewById(R.id.play_button)
        startButton.setEnabled(false)
        stopButton = findViewById(R.id.stop_button)
        stopButton.setEnabled(false)

        balanceSlider = findViewById(R.id.balance_slider)

        balanceSlider.addOnChangeListener { slider, f, bool ->
            setPlaybackBalance(f)
        }


        recordingDeviceSpinner = findViewById(R.id.recording_devices_spinner)
        recordingDeviceSpinner.setDirectionType(AudioManager.GET_DEVICES_INPUTS)
        recordingDeviceSpinner.onItemSelectedListener = object :
            AdapterView.OnItemSelectedListener {
            override fun onItemSelected(
                adapterView: AdapterView<*>?,
                view: View?,
                i: Int,
                l: Long
            ) {
                setRecordingDeviceID(getRecordingDeviceId(), getRecordingDeviceChannelCount())
                recordingDeviceSelected = true
                if(playbackDeviceSelected) startButton.setEnabled(true)
            }
            override fun onNothingSelected(adapterView: AdapterView<*>?) {
                // Do nothing
            }
        }
        playbackDeviceSpinner = findViewById(R.id.playback_devices_spinner)
        playbackDeviceSpinner.setDirectionType(AudioManager.GET_DEVICES_OUTPUTS)
        playbackDeviceSpinner.onItemSelectedListener = object :
            AdapterView.OnItemSelectedListener {
            override fun onItemSelected(
                adapterView: AdapterView<*>?,
                view: View?,
                i: Int,
                l: Long
            ) {
                setPlaybackDeviceID(getPlaybackDeviceId(), getPlaybackDeviceChannelCounts())
                playbackDeviceSelected = true
                if(recordingDeviceSelected) startButton.setEnabled(true)
            }
            override fun onNothingSelected(adapterView: AdapterView<*>?) {
                // Do nothing
            }
        }

    }

    external fun startPlayback(): Void
    external fun stopPlayback(): Void
    external fun setPlaybackBalance(balance: Float): Void
    external fun setRecordingDeviceID(id: Int, channelCount: Int): Void

    external fun setPlaybackDeviceID(id: Int, channelCount: Int): Void

    val permissions = arrayOf(
        Manifest.permission.RECORD_AUDIO,
        Manifest.permission.MODIFY_AUDIO_SETTINGS,
        Manifest.permission.BLUETOOTH_CONNECT
    )

    fun startButtonPressed(view: View) {
        for(permission in permissions) {
            if (ActivityCompat.checkSelfPermission(
                    this,
                    permission
                ) == PackageManager.PERMISSION_DENIED
            ) {
                requestPermissions()
            }
        }
        startPlayback()
        stopButton.setEnabled(true)
        startButton.setEnabled(false)
        recordingDeviceSpinner.setEnabled(false)
        playbackDeviceSpinner.setEnabled(false)
    }



    fun stopButtonPressed(view: View) {
        stopPlayback()
        stopButton.setEnabled(false)
        startButton.setEnabled(true)
        recordingDeviceSpinner.setEnabled(true)
        playbackDeviceSpinner.setEnabled(true)
    }
    fun requestPermissions() {
        ActivityCompat.requestPermissions(this, permissions, 69)
    }

    override fun onRequestPermissionsResult(
        requestCode: Int,
        permissions: Array<out String>,
        grantResults: IntArray
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        startPlayback()
    }

    private fun getRecordingDeviceId(): Int {
        return (recordingDeviceSpinner.getSelectedItem() as AudioDeviceListEntry).id
    }

    private fun getPlaybackDeviceId(): Int {
        return (playbackDeviceSpinner.getSelectedItem() as AudioDeviceListEntry).id
    }

    private fun getRecordingDeviceChannelCount(): Int {
        val info: AudioDeviceInfo =
            (recordingDeviceSpinner.getSelectedItem() as AudioDeviceListEntry).deviceInfo ?: return 1
        return if (info.channelCounts.contains(2)) 2
        else 1
    }

    private fun getPlaybackDeviceChannelCounts(): Int {
        val info: AudioDeviceInfo =
            (playbackDeviceSpinner.getSelectedItem() as AudioDeviceListEntry).deviceInfo ?: return 1
        return if (info.channelCounts.contains(2)) 2
        else 1
    }

    companion object {
        // Used to load the 'denoiser' library on application startup.
        init {
            System.loadLibrary("denoiser")
        }
    }

}