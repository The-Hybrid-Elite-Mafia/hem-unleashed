package com.hybridelitemafia.unleashed.soundtest

import org.junit.Assert.assertEquals
import org.junit.Test

class SessionsTest {
    private val report = """
        players:
          AudioPlaybackConfiguration piid:39 deviceId:2 type:android.media.AudioTrack u/pid:10150/5060 state:started attr:AudioAttributes: usage=USAGE_MEDIA content=CONTENT_TYPE_MUSIC flags=0x800 tags= bundle=null sessionId:105 mutedState:none
          AudioPlaybackConfiguration piid:47 deviceId:0 type:android.media.AudioTrack u/pid:10150/5060 state:released attr:AudioAttributes: usage=USAGE_MEDIA sessionId:113
          AudioPlaybackConfiguration piid:51 deviceId:0 type:android.media.SoundPool u/pid:1000/1500 state:idle attr:AudioAttributes: usage=USAGE_ASSISTANCE_SONIFICATION sessionId:121
          something else u/pid:10150/5060 state:started sessionId:999
          AudioPlaybackConfiguration piid:60 type:AAudio u/pid:10150/5060 state:paused attr:x sessionId:0
    """
    @Test fun findsOnlyThatAppsLiveSessions() = assertEquals(setOf(105), Sessions.parse(report, 10150))
    @Test fun otherAppsStaySeparate() = assertEquals(setOf(121), Sessions.parse(report, 1000))
    @Test fun nothingFound() = assertEquals(emptySet<Int>(), Sessions.parse("", 10150))
}
