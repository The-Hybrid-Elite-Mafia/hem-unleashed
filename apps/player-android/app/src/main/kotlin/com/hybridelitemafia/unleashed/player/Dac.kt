// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player

import android.app.PendingIntent
import android.content.*
import android.hardware.usb.*
import android.media.VolumeProvider
import android.os.Build
import android.os.ParcelFileDescriptor
import android.os.SystemClock
import kotlinx.coroutines.Job
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

/** A USB DAC while our own driver plays on it. The phone does not see it as a sound device during that time. */
object Dac {
    class Held(val name: String, val knob: Boolean) // knob: the DAC has a volume of its own
    @Volatile var now: Held? = null; private set
    @Volatile private var changed = -60_000L // when we last took it or gave it back
    /** The phone reports a DAC we take as unplugged, and one we give back as new. Neither is true. */
    fun ours() = now != null || SystemClock.elapsedRealtime() - changed < 4000

    private const val ALLOW = "com.hybridelitemafia.unleashed.player.USB"
    private const val STEPS = 40
    private const val STEP_DB = 1.5
    private fun saved(c: Context) = c.getSharedPreferences("dac", Context.MODE_PRIVATE)
    /** A DAC we never met starts quiet: 30 dB down. */
    private fun step(c: Context, name: String) = saved(c).getInt(name, STEPS - 20)
    private fun db(step: Int) = if (step == 0) -100.0 else (step - STEPS) * STEP_DB

    private fun name(d: UsbDevice) = d.productName?.trim()?.ifEmpty { null } ?: "USB DAC"
    private fun plays(d: UsbDevice) = (0 until d.interfaceCount).map(d::getInterface).any { i ->
        i.interfaceClass == UsbConstants.USB_CLASS_AUDIO && i.interfaceSubclass == 2 &&
            (0 until i.endpointCount).map(i::getEndpoint).any { it.type == UsbConstants.USB_ENDPOINT_XFER_ISOC && it.direction == UsbConstants.USB_DIR_OUT }
    }

    private var waiting = false
    fun open(c: Context): Pack {
        fun no(why: String) = Pack().i(-1).s(why)
        val usb = c.getSystemService(UsbManager::class.java) ?: return no("This phone has no USB for a DAC")
        val d = usb.deviceList.values.firstOrNull(::plays) ?: return no("No USB DAC is plugged in")
        if (!usb.hasPermission(d)) { ask(c, usb, d); return no("Say yes to the phone's question, and ${name(d)} will play") }
        changed = SystemClock.elapsedRealtime()
        val line = usb.openDevice(d) ?: return no("The phone would not open ${name(d)}")
        try {
            val file = ParcelFileDescriptor.fromFd(line.fileDescriptor).detachFd() // a copy, which the driver closes
            return Pack().i(file).s(name(d)).b(line.rawDescriptors).d(db(step(c, name(d))))
        } finally { line.close() }
    }
    private fun ask(c: Context, usb: UsbManager, d: UsbDevice) {
        synchronized(this) { if (waiting) return; waiting = true }
        val answer = object : BroadcastReceiver() {
            override fun onReceive(x: Context, i: Intent) {
                c.unregisterReceiver(this)
                synchronized(Dac) { waiting = false }
                if (usb.deviceList.values.any { it.deviceName == d.deviceName && usb.hasPermission(it) }) Core.play()
            }
        }
        if (Build.VERSION.SDK_INT >= 33) c.registerReceiver(answer, IntentFilter(ALLOW), Context.RECEIVER_NOT_EXPORTED)
        else @Suppress("UnspecifiedRegisterReceiverFlag") c.registerReceiver(answer, IntentFilter(ALLOW))
        // The phone writes its answer into this message, so it has to be changeable. It can only reach this app.
        usb.requestPermission(d, PendingIntent.getBroadcast(c, 0, Intent(ALLOW).setPackage(c.packageName), if (Build.VERSION.SDK_INT >= 31) PendingIntent.FLAG_MUTABLE else 0))
    }

    /** From the player's own thread. */
    fun held(message: ByteArray?) {
        changed = SystemClock.elapsedRealtime()
        now = message?.let { val u = Unpack(it); Held(u.s(), u.flag()) }
        Core.scope.launch { Core.dacChanged() }
    }

    @Volatile private var turner: VolumeProvider? = null
    /** The DAC's volume, 0 to 1. Null when the phone's own volume is the one that counts. */
    fun level(): Float? = turner?.takeIf { now != null }?.let { it.currentVolume / STEPS.toFloat() }
    fun level(to: Float) { turner?.onSetVolumeTo(Math.round(to * STEPS)) }
    /** The phone's volume keys turn the DAC while we hold it. */
    fun volume(c: Context, d: Held): VolumeProvider = object : VolumeProvider(VOLUME_CONTROL_ABSOLUTE, STEPS, step(c, d.name)) {
        override fun onAdjustVolume(direction: Int) { if (direction != 0) onSetVolumeTo(currentVolume + direction) }
        override fun onSetVolumeTo(volume: Int) {
            val v = volume.coerceIn(0, STEPS)
            currentVolume = v
            saved(c).edit().putInt(d.name, v).apply()
            Core.go { Core.io { Native.ask(Do.DacVolume, Pack().d(db(v))) } }
        }
    }.also { turner = it }

    // Paused for a while: other apps may want it.
    private var rest: Job? = null
    fun pausedOrNot(sounding: Boolean) {
        if (sounding || now == null) { rest?.cancel(); rest = null }
        else if (rest?.isActive != true) rest = Core.scope.launch { delay(15_000); Core.io { Native.ask(Do.DacRest) } }
    }
}
