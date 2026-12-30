# Called by name from the C++ side.
-keep class com.hybridelitemafia.unleashed.equalizer.Native { native <methods>; }
-keep class com.hybridelitemafia.unleashed.equalizer.Visuals { native <methods>; }
# Started by name by the helper app, for the one-time permission.
-keep class com.hybridelitemafia.unleashed.equalizer.GrantService { <init>(...); }
