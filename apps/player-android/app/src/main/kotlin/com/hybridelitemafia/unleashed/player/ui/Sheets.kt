// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
package com.hybridelitemafia.unleashed.player.ui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.*
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.*
import androidx.compose.foundation.text.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.focus.*
import androidx.compose.ui.geometry.*
import androidx.compose.ui.graphics.*
import androidx.compose.ui.input.nestedscroll.nestedScroll
import androidx.compose.ui.semantics.*
import androidx.compose.ui.text.*
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.*
import androidx.compose.ui.unit.*
import kotlin.math.roundToInt

class Choice(val title: String, val detail: String = "", val on: Boolean? = null, val alarm: Boolean = false, val act: () -> Unit)

/** What lies over the screen: a menu, a question, or a page of facts. */
sealed class Over {
    class Menu(val title: String, val detail: String = "", val choices: List<Choice>) : Over()
    class Ask(val title: String, val start: String = "", val number: Boolean = false, val ok: String = "Save", val second: String? = null, val secondStart: String = "", val done: (String, String) -> Unit) : Over()
    /** Pick any color. done(null) means back to our own. */
    class Paint(val title: String, val start: Color, val standard: Color, val done: (Color?) -> Unit) : Over()
    /** Anything else in a pop-up. */
    class Own(val title: String, val body: @Composable ColumnScope.(close: () -> Unit) -> Unit) : Over()
    class Facts(val title: String, val buttons: List<Pair<String, () -> Unit>> = emptyList(), val facts: () -> List<Pair<String, String>>) : Over()
}

@Composable
fun Overlay(o: Over, close: () -> Unit) {
    val s = LocalSkin.current
    BackHandler(onBack = close)
    // The dark behind a pop-up reaches over the frame too.
    Box(Modifier.fillMaxSize().drawBehind { drawRect(Color.Black.copy(alpha = .62f), Offset(-4000f, -4000f), Size(size.width + 8000f, size.height + 8000f)) }.clickable(remember { MutableInteractionSource() }, null, onClickLabel = "Close", onClick = close), if (LocalWide.current) Alignment.Center else Alignment.BottomCenter) {
        Column(Modifier.widthIn(max = 560.dp).fillMaxWidth().drawBehind { drawRect(Color(0xFF02070A), Offset(16f, 16f), Size(size.width - 32f, size.height - 32f)) }
            .sheet().clickable(remember { MutableInteractionSource() }, null) {}.padding(24.u)) {
            when (o) {
                is Over.Menu -> {
                    Head(o.title, o.detail)
                    Glass(Modifier.fillMaxWidth()) { LazyColumn(Modifier.fillMaxWidth()) {
                        items(o.choices) { c ->
                            val s = LocalSkin.current
                            Row(Modifier.fillMaxWidth().ruled().background(if (c.on == true) s.meter.copy(alpha = .5f) else Color.Transparent).heightIn(min = 52.dp).clickable(role = Role.Button) { close(); c.act() }.padding(horizontal = 14.dp, vertical = 8.dp).semantics { if (c.on != null) selected = c.on },
                                verticalAlignment = Alignment.CenterVertically) {
                                Column(Modifier.weight(1f)) {
                                    Txt(c.title, body(16, if (c.alarm) s.alarm else if (c.on == true) s.accent else s.text, FontWeight.Medium), lines = 2)
                                    if (c.detail.isNotEmpty()) Txt(c.detail, body(13, s.soft), lines = 3)
                                }
                                if (c.on != null) Pick(c.on)
                            }
                        }
                    } }
                }
                is Over.Ask -> {
                    Head(o.title, "")
                    var a by remember(o) { mutableStateOf(TextFieldValue(o.start, TextRange(0, o.start.length))) }
                    var b by remember(o) { mutableStateOf(TextFieldValue(o.secondStart)) }
                    val done = { close(); o.done(a.text.trim(), b.text.trim()) }
                    Field(a, { a = it }, o.title, o.number, true, if (o.second == null) done else null)
                    if (o.second != null) {
                        Txt(o.second, body(14, s.soft), Modifier.padding(start = 14.dp, top = 10.dp, bottom = 4.dp))
                        Field(b, { b = it }, o.second, false, false, done)
                    }
                    Row(Modifier.padding(top = 10.dp), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        Push("Cancel", close, Modifier.weight(1f))
                        Push(o.ok, done, Modifier.weight(1f), Look.Filled)
                    }
                }
                is Over.Own -> { Head(o.title, ""); o.body(this, close) }
                is Over.Paint -> {
                    Head(o.title, "")
                    fun parts(c: Color) = FloatArray(3).also { android.graphics.Color.colorToHSV(c.toArgb(), it) }
                    var hsv by remember(o) { mutableStateOf(parts(o.start)) }
                    fun set(i: Int, v: Float) { hsv = hsv.copyOf().also { it[i] = v } }
                    val c = Color.hsv(hsv[0].coerceIn(0f, 360f), hsv[1], hsv[2])
                    Glass(Modifier.fillMaxWidth()) { Column(Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 10.dp)) {
                        Box(Modifier.fillMaxWidth().height(44.dp).background(c, androidx.compose.foundation.shape.RoundedCornerShape(8.dp)).semantics { contentDescription = "This color" })
                        Txt("Color", body(13, s.soft), Modifier.padding(top = 10.dp))
                        // Six blends of two colors beside each other. One blend of seven makes some graphics drivers crash.
                        Canvas(Modifier.fillMaxWidth().padding(horizontal = 85.u).height(8.dp)) {
                            for (i in 0..5) {
                                val from = (size.width * i / 6).roundToInt().toFloat(); val to = (size.width * (i + 1) / 6).roundToInt().toFloat()
                                drawRect(Brush.horizontalGradient(listOf(Color.hsv(i * 60f, 1f, 1f), Color.hsv((i + 1) * 60f, 1f, 1f)), from, to), Offset(from, 0f), Size(to - from, size.height))
                            }
                        }
                        Slide("Color", hsv[0] / 360, { set(0, it * 360) }, Modifier.fillMaxWidth(), tint = c)
                        Txt("Strength", body(13, s.soft)); Slide("Strength", hsv[1], { set(1, it) }, Modifier.fillMaxWidth(), tint = c)
                        // Not all the way down: a black band could not be seen.
                        Txt("Brightness", body(13, s.soft)); Slide("Brightness", (hsv[2] - .35f) / .65f, { set(2, .35f + it * .65f) }, Modifier.fillMaxWidth(), tint = c)
                    } }
                    Row(Modifier.padding(top = 10.dp), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        Push("Standard", { close(); o.done(null) }, Modifier.weight(1f))
                        Push("Use it", { close(); o.done(c) }, Modifier.weight(1f), Look.Filled)
                    }
                }
                is Over.Facts -> {
                    Head(o.title, "")
                    Glass(Modifier.fillMaxWidth().weight(1f, false)) { LazyColumn(Modifier.fillMaxWidth(), contentPadding = PaddingValues(vertical = 8.dp)) {
                        items(o.facts()) { (k, v) ->
                            val s = LocalSkin.current
                            Row(Modifier.fillMaxWidth().padding(horizontal = 14.dp, vertical = 6.dp)) {
                                Txt(k, body(14, s.soft), Modifier.width(112.dp), 2)
                                Txt(v, body(14, s.text, FontWeight.Medium), Modifier.weight(1f), 6)
                            }
                        }
                    } }
                    if (o.buttons.isNotEmpty()) Row(Modifier.padding(top = 10.dp), horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        o.buttons.forEachIndexed { i, (name, act) -> Push(name, { close(); act() }, Modifier.weight(1f), if (i == o.buttons.lastIndex) Look.Filled else Look.Plain) }
                    }
                }
            }
        }
    }
}

@Composable
private fun Head(title: String, detail: String) = Column(Modifier.padding(start = 14.dp, end = 14.dp, top = 8.dp, bottom = 8.dp)) {
    val s = LocalSkin.current
    Txt(title, body(18, s.text, FontWeight.Bold), lines = 2)
    if (detail.isNotEmpty()) Txt(detail, body(13, s.soft), lines = 7)
}

@Composable
fun Field(value: TextFieldValue, onChange: (TextFieldValue) -> Unit, label: String, number: Boolean = false, focus: Boolean = false, done: (() -> Unit)? = null, modifier: Modifier = Modifier, lines: Int = 1, hint: String = "") {
    val s = LocalGlass.current
    val f = remember { FocusRequester() }
    BasicTextField(value, onChange, modifier.fillMaxWidth().focusRequester(f).semantics { contentDescription = label }, textStyle = body(17, s.text), singleLine = lines == 1, maxLines = lines, cursorBrush = SolidColor(s.accent),
        keyboardOptions = KeyboardOptions(keyboardType = if (number) KeyboardType.Decimal else KeyboardType.Text, imeAction = if (lines > 1) ImeAction.Default else if (done != null) ImeAction.Done else ImeAction.Next),
        keyboardActions = if (done != null) KeyboardActions(onDone = { done() }) else KeyboardActions.Default,
        decorationBox = { inner -> Glass(Modifier.fillMaxWidth(), LocalArmor.current.rimScreen, 40) { Box(Modifier.fillMaxWidth().heightIn(min = 46.dp).padding(horizontal = 14.dp, vertical = if (lines > 1) 12.dp else 0.dp), Alignment.CenterStart) { if (value.text.isEmpty() && hint.isNotEmpty()) Txt(hint, body(17, s.soft), Modifier.clearAndSetSemantics {}); inner() } } })
    if (focus) LaunchedEffect(Unit) { f.requestFocus() }
}

/** Dark enough behind a pop-up to see only the pop-up, with its own rim around it. */
@Composable
private fun Modifier.sheet(): Modifier { val a = LocalArmor.current; val unit = LocalUnit.current; return drawBehind { rim(a.rimWindow, Rect(Offset.Zero, size), unit) } }

/** A page with a title and a way back, used by the menu, settings and lyrics. What is on it lies behind glass. */
@Composable
fun Page(title: String, back: (() -> Unit)?, tab: Tab, p: PlayerState, player: PlayerActions, open: () -> Unit, extra: Pair<String, () -> Unit>? = null, top: @Composable () -> Unit = {}, content: @Composable ColumnScope.() -> Unit) =
    Plate(tab, player::tab, { MiniPlayer(p, player, open) }) {
        TitleRow(title, back = back) { if (extra != null) Push(extra.first, extra.second, Modifier.width(300.u)) }
        top()
        // Whoever scrolls has stopped typing.
        val keys = androidx.compose.ui.platform.LocalSoftwareKeyboardController.current
        val quiet = remember(keys) { object : androidx.compose.ui.input.nestedscroll.NestedScrollConnection {
            override fun onPreScroll(available: Offset, source: androidx.compose.ui.input.nestedscroll.NestedScrollSource): Offset { if (source == androidx.compose.ui.input.nestedscroll.NestedScrollSource.UserInput) keys?.hide(); return Offset.Zero }
        } }
        Glass(Modifier.weight(1f).fillMaxWidth().nestedScroll(quiet)) { Column(Modifier.fillMaxSize(), content = content) }
    }

@Composable
fun MenuRow(title: String, detail: String = "", trailing: @Composable () -> Unit = {}, onClick: () -> Unit) {
    val s = LocalSkin.current
    Row(Modifier.fillMaxWidth().ruled().heightIn(min = 58.dp).clickable(role = Role.Button, onClick = onClick).padding(start = 14.dp, end = 8.dp, top = 8.dp, bottom = 8.dp), verticalAlignment = Alignment.CenterVertically) {
        Column(Modifier.weight(1f).padding(end = 8.dp)) {
            Txt(title, body(16, s.text, FontWeight.Medium), lines = 3)
            if (detail.isNotEmpty()) Txt(detail, body(13, s.soft), lines = 6)
        }
        trailing()
    }
}
