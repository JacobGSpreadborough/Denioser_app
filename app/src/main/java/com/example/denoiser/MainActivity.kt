package com.example.denoiser

import android.Manifest
import android.content.pm.PackageManager
import android.media.AudioDeviceInfo
import android.media.AudioManager
import android.os.Bundle
import android.util.Log
import android.view.View
import android.widget.Button
import androidx.appcompat.app.AppCompatActivity
import androidx.core.app.ActivityCompat
import com.example.denoiser.databinding.ActivityMainBinding


class MainActivity : AppCompatActivity() {

    private lateinit var audioManager: AudioManager
    private lateinit var btDevice: AudioDeviceInfo
    private lateinit var binding: ActivityMainBinding

    private lateinit var startButton: Button
    private lateinit var stopButton: Button

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        // want buttons to be disabled until BT is connected
        binding = ActivityMainBinding.inflate(layoutInflater)
        setContentView(binding.root)
        startButton = findViewById(R.id.play_button)
        startButton.setEnabled(false)
        stopButton = findViewById(R.id.stop_button)
        stopButton.setEnabled(false)

        audioManager = getSystemService(AUDIO_SERVICE) as AudioManager
        audioManager.mode = AudioManager.MODE_IN_COMMUNICATION

        // get list of bluetooth devices and select first one that is a Sco or BLE headset
        val btDevices = audioManager.availableCommunicationDevices
        for(device in btDevices) {
            if(device.type == AudioDeviceInfo.TYPE_BLUETOOTH_SCO || device.type == AudioDeviceInfo.TYPE_BLE_HEADSET) {
                btDevice = device
                break
            }
        }
        val result = audioManager.setCommunicationDevice(btDevice)
        Log.d("Bluetooth Status", "setCommunicationDevice: $result")
        if(result) {
            Log.d("Bluetooth Status", "Connected to ${btDevice.productName}")

            //setPlaybackDeviceID(btDevice.id)
            //setRecordingDeviceID(btDevice.id)

            startButton.setEnabled(true)
        }

    }

    external fun startPlayback(): Void
    external fun stopPlayback(): Void
    external fun setNoiseReductionEnabled(enabled: Boolean): Void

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
    }



    fun stopButtonPressed(view: View) {
        stopPlayback()
        stopButton.setEnabled(false)
        startButton.setEnabled(true)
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
    }

    companion object {
        // Used to load the 'denoiser' library on application startup.
        init {
            System.loadLibrary("denoiser")
        }
    }

}