// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.Manifest
import android.content.ComponentName
import android.content.Context
import android.content.ServiceConnection
import android.content.pm.PackageManager
import android.os.Binder
import android.os.Handler
import android.os.IBinder
import android.os.Looper
import android.os.Parcel
import android.os.RemoteException
import rikka.shizuku.Shizuku
import kotlin.system.exitProcess

/**
 * Gets the one-time permission to read the phone's list of playing sounds, without a computer.
 * The free helper app Shizuku runs [GrantService] with the phone's own shell rights, after the user says yes to it.
 * All that service can do is give this app that one permission. It stays given until the app is removed.
 */
class Helper(private val context: Context, private val done: (Result) -> Unit) {
    enum class Result { GIVEN, REFUSED, FAILED }

    private val main = Handler(Looper.getMainLooper())
    private val answer = Shizuku.OnRequestPermissionResultListener { code, result ->
        if (code == ASK) if (result == PackageManager.PERMISSION_GRANTED) bind() else done(Result.REFUSED)
    }
    private val args = Shizuku.UserServiceArgs(ComponentName(context.packageName, GrantService::class.java.name))
        .daemon(false).processNameSuffix("grant").version(1)
    private val link = object : ServiceConnection {
        override fun onServiceConnected(name: ComponentName, service: IBinder) {
            val out = Parcel.obtain()
            val back = Parcel.obtain()
            try {
                service.transact(GrantService.GRANT, out, back, 0)
            } catch (_: RemoteException) {
                // Judged below by whether the permission is really there.
            } finally {
                out.recycle()
                back.recycle()
            }
            main.post { finish() }
        }
        override fun onServiceDisconnected(name: ComponentName) = Unit
    }

    init { Shizuku.addRequestPermissionResultListener(answer) }
    fun close() { Shizuku.removeRequestPermissionResultListener(answer) }

    fun ask() {
        try {
            when {
                Shizuku.isPreV11() -> done(Result.FAILED)
                Shizuku.checkSelfPermission() == PackageManager.PERMISSION_GRANTED -> bind()
                else -> Shizuku.requestPermission(ASK)
            }
        } catch (_: RuntimeException) {
            done(Result.FAILED)
        }
    }

    private fun bind() = try {
        Shizuku.bindUserService(args, link)
    } catch (_: RuntimeException) {
        done(Result.FAILED)
    }

    private fun finish() {
        try { Shizuku.unbindUserService(args, link, true) } catch (_: RuntimeException) { }
        done(if (given(context)) Result.GIVEN else Result.FAILED)
    }

    companion object {
        const val APP = "moe.shizuku.privileged.api"
        private const val ASK = 7
        fun given(c: Context) = c.checkSelfPermission(Manifest.permission.DUMP) == PackageManager.PERMISSION_GRANTED
        fun installed(c: Context) = c.packageManager.getLaunchIntentForPackage(APP) != null
        fun running() = Shizuku.pingBinder()
    }
}

/** Runs outside our app, started by the helper. */
class GrantService : Binder() {
    override fun onTransact(code: Int, data: Parcel, reply: Parcel?, flags: Int): Boolean = when (code) {
        GRANT -> { grant(); true }
        LEAVE -> exitProcess(0)
        else -> super.onTransact(code, data, reply, flags)
    }

    companion object {
        const val GRANT = IBinder.FIRST_CALL_TRANSACTION
        private const val LEAVE = 16777115  // the helper's own number for "close yourself"
        fun grant(): Int = ProcessBuilder("/system/bin/pm", "grant", "com.hybridelitemafia.unleashed.equalizer", Manifest.permission.DUMP)
            .redirectErrorStream(true).start().run { inputStream.readBytes(); waitFor() }

        /** For the automatic test, which has the same shell rights as the helper. */
        @JvmStatic fun main(a: Array<String>) = println("grant exit ${grant()}")
    }
}
