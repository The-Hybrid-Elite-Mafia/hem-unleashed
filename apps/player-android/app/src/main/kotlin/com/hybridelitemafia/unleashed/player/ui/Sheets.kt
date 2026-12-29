// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player.ui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.*
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.*
import androidx.compose.ui.unit.*

class Choice(val title: String, val detail: String = "", val on: Boolean? = null, val alarm: Boolean = false, val act: () -> Unit)

/** What lies over the screen: a menu, a question, or a page of facts. */
sealed class Over {
    class Menu(val title: String, val detail: String = "", val choices: List<Choice>) : Over()
    class Ask(val title: String, val start: String = "", val number: Boolean = false, val ok: String = "Save", val second: String? = null, val secondStart: String = "", val done: (String, String) -> Unit) : Over()
    class Facts(val title: String, val facts: () -> List<Pair<String, String>>) : Over()
}

@Composable
fun Overlay(o: Over, close: () -> Unit) {
    val s = LocalSkin.current
    BackHandler(onBack = close)
    Box(Modifier.fillMaxSize().background(Color.Black.copy(alpha = .6f)).clickable(remember { MutableInteractionSource() }, null, onClickLabel = "Close", onClick = close).imePadding(), Alignment.BottomCenter) {
        val round = RoundedCornerShape(topStart = 20.dp, topEnd = 20.dp)
        Column(Modifier.widthIn(max = 560.dp).fillMaxWidth().padding(top = 60.dp).clip(round).background(s.panel).clickable(remember { MutableInteractionSource() }, null) {}.navigationBarsPadding().padding(vertical = 14.dp)) {
            when (o) {
                is Over.Menu -> {
                    Head(o.title, o.detail)
                    LazyColumn {
                        items(o.choices) { c ->
                            Row(Modifier.fillMaxWidth().heightIn(min = 52.dp).clickable(role = Role.Button) { close(); c.act() }.padding(horizontal = 20.dp, vertical = 8.dp).semantics { if (c.on != null) selected = c.on },
                                verticalAlignment = Alignment.CenterVertically) {
                                Column(Modifier.weight(1f)) {
                                    Txt(c.title, body(16, if (c.alarm) s.alarm else if (c.on == true) s.accent else s.text, FontWeight.Medium), lines = 2)
                                    if (c.detail.isNotEmpty()) Txt(c.detail, body(13, s.soft), lines = 3)
                                }
                                if (c.on == true) Icon(Icons.check, s.accent, 20.dp)
                            }
                        }
                    }
                }
                is Over.Ask -> {
                    Head(o.title, "")
                    var a by remember(o) { mutableStateOf(TextFieldValue(o.start, TextRange(0, o.start.length))) }
                    var b by remember(o) { mutableStateOf(TextFieldValue(o.secondStart)) }
                    val done = { close(); o.done(a.text.trim(), b.text.trim()) }
                    Field(a, { a = it }, o.title, o.number, true, if (o.second == null) done else null)
                    if (o.second != null) {
                        Txt(o.second, body(14, s.soft), Modifier.padding(start = 20.dp, top = 10.dp, bottom = 4.dp))
                        Field(b, { b = it }, o.second, false, false, done)
                    }
                    Row(Modifier.padding(horizontal = 20.dp, vertical = 14.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                        Push("Cancel", close, Modifier.weight(1f))
                        Push(o.ok, done, Modifier.weight(1f), Look.Filled)
                    }
                }
                is Over.Facts -> {
                    Head(o.title, "")
                    LazyColumn {
                        items(o.facts()) { (k, v) ->
                            Row(Modifier.fillMaxWidth().padding(horizontal = 20.dp, vertical = 6.dp)) {
                                Txt(k, body(14, s.soft), Modifier.width(140.dp), 2)
                                Txt(v, body(14, s.text, FontWeight.Medium), Modifier.weight(1f), 6)
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun Head(title: String, detail: String) = Column(Modifier.padding(start = 20.dp, end = 20.dp, bottom = 10.dp)) {
    val s = LocalSkin.current
    Txt(title, display(22, s.text), lines = 2)
    if (detail.isNotEmpty()) Txt(detail, body(13, s.soft), lines = 2)
}

@Composable
fun Field(value: TextFieldValue, onChange: (TextFieldValue) -> Unit, label: String, number: Boolean = false, focus: Boolean = false, done: (() -> Unit)? = null, modifier: Modifier = Modifier.padding(horizontal = 20.dp), lines: Int = 1) {
    val s = LocalSkin.current
    val f = remember { FocusRequester() }
    BasicTextField(value, onChange, modifier.fillMaxWidth().focusRequester(f).semantics { contentDescription = label }, textStyle = body(17, s.text), singleLine = lines == 1, maxLines = lines, cursorBrush = SolidColor(s.accent),
        keyboardOptions = KeyboardOptions(keyboardType = if (number) KeyboardType.Decimal else KeyboardType.Text, imeAction = if (lines > 1) ImeAction.Default else if (done != null) ImeAction.Done else ImeAction.Next),
        keyboardActions = if (done != null) KeyboardActions(onDone = { done() }) else KeyboardActions.Default,
        decorationBox = { inner -> Box(Modifier.fillMaxWidth().heightIn(min = 50.dp).clip(RoundedCornerShape(10.dp)).background(s.well).border(1.dp, s.edge, RoundedCornerShape(10.dp)).padding(horizontal = 14.dp, vertical = if (lines > 1) 12.dp else 0.dp), Alignment.CenterStart) { inner() } })
    if (focus) LaunchedEffect(Unit) { f.requestFocus() }
}

/** A plain page with a title and a way back, used by the menu, settings and lyrics. */
@Composable
fun Page(title: String, back: (() -> Unit)?, tab: Tab, p: PlayerState, player: PlayerActions, open: () -> Unit, extra: Pair<String, () -> Unit>? = null, content: @Composable ColumnScope.() -> Unit) {
    val s = LocalSkin.current
    Column(Modifier.fillMaxSize().background(s.page).statusBarsPadding()) {
        Row(Modifier.fillMaxWidth().padding(start = if (back != null) 8.dp else 20.dp, end = 12.dp, top = 8.dp, bottom = 6.dp).heightIn(min = 48.dp), verticalAlignment = Alignment.CenterVertically) {
            if (back != null) IconButton(Icons.back, "Back", s.text, back)
            Txt(title, display(if (back != null) 24 else 32, s.text), Modifier.weight(1f))
            if (extra != null) Box(Modifier.heightIn(min = 48.dp).clickable(role = Role.Button, onClick = extra.second).padding(horizontal = 8.dp), Alignment.Center) { Txt(extra.first, body(14, s.accent, FontWeight.SemiBold)) }
        }
        Column(Modifier.weight(1f).fillMaxWidth().imePadding(), content = content)
        MiniPlayer(p, player, open)
        Column(Modifier.background(s.bar).navigationBarsPadding()) { BottomBar(tab, player::tab) }
    }
}

@Composable
fun MenuRow(title: String, detail: String = "", trailing: @Composable () -> Unit = {}, onClick: () -> Unit) {
    val s = LocalSkin.current
    Row(Modifier.fillMaxWidth().heightIn(min = 58.dp).clickable(role = Role.Button, onClick = onClick).padding(horizontal = 20.dp, vertical = 9.dp), verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f).padding(end = 12.dp)) {
            Txt(title, body(16, s.text, FontWeight.Medium), lines = 2)
            if (detail.isNotEmpty()) Txt(detail, body(13, s.soft), lines = 3)
        }
        trailing()
    }
}
