// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.equalizer

import android.Manifest
import android.app.ActivityManager
import android.app.NotificationManager
import android.content.Intent
import android.os.ParcelFileDescriptor
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import androidx.test.rule.GrantPermissionRule
import com.hybridelitemafia.unleashed.equalizer.ui.Over
import org.junit.*
import org.junit.Assert.*
import org.junit.runner.RunWith

/** Close means closed: off the sound, no notification, not in the list of open apps, and it does not come back by itself. */
@RunWith(AndroidJUnit4::class)
class RealCloseTest {
    @get:Rule val may: GrantPermissionRule = GrantPermissionRule.grant(Manifest.permission.RECORD_AUDIO, *if (android.os.Build.VERSION.SDK_INT >= 33) arrayOf(Manifest.permission.POST_NOTIFICATIONS) else emptyArray())
    private val i = InstrumentationRegistry.getInstrumentation()
    private val c = i.targetContext
    private fun until(what: String, f: () -> Boolean) { val end = System.currentTimeMillis() + 40_000; while (!f()) { assertTrue("$what: ${Store.now}", System.currentTimeMillis() < end); Thread.sleep(200) } }
    private fun shell(s: String) = ParcelFileDescriptor.AutoCloseInputStream(i.uiAutomation.executeShellCommand(s)).use { String(it.readBytes()) }
    private fun tasks() = c.getSystemService(ActivityManager::class.java).appTasks.size
    private fun running() = "EqService" in shell("dumpsys activity services ${c.packageName}").substringBefore("Connection bindings")
    private fun open(): MainActivity {
        val a = i.startActivitySync(Intent(c, MainActivity::class.java).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)) as MainActivity
        i.runOnMainSync { Store.change { Saved(suggest = false) } }
        until("it runs") { Store.now.attached }; assertTrue(running()); assertEquals(1, tasks())
        return a
    }
    private fun closed() {
        until("the equalizer lets go") { !Store.now.running && !Store.now.attached }
        until("off the list of open apps") { tasks() == 0 }
        until("no notification") { c.getSystemService(NotificationManager::class.java).activeNotifications.isEmpty() }
        until("the service is gone") { !running() }
        Thread.sleep(6000); assertFalse("it stays closed", running()); assertEquals(0, tasks())
    }

    @Test fun theButton() {
        val a = open()
        i.runOnMainSync { a.screens.quit(); (a.screens.over as Over.Menu).choices.first { it.title == "Close it" }.act() }
        closed()
        open(); i.runOnMainSync { EqService.quit(c) }; closed()   // and it opens again after
    }
    @Test fun theNotification() { open(); EqService.run(c, EqService.CLOSE); closed() }
}
