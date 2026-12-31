// How bright a small lamp is now. place: 0 to 1 in its own row, group: which row. The same in the lamps and in their halos.
float lampLight(float place, float group, float red) {
    vec4 m = materialParams.music; // bass pulse, voice, level, turn
    if (group < 1.5) return .55 + 1.6 * m.x;                                                // front and bumper: the bass
    if (group < 2.5) return .50 + 1.8 * max(m.x * .6, m.z * step(abs(place - .5) * 2., m.z * 1.3)); // roof: from the middle out
    if (group < 3.5) return .30 + 1.7 * m.y * (.5 + .5 * sin((place * 3. - m.w * 1.2) * 6.2832));   // skirt: runs with the voice
    if (group < 4.5) { float on = smoothstep(-.05, .05, m.z * 1.05 - place); return .16 + on * (1.0 + .9 * m.x); } // trailer: as far as it is loud
    return .8 + 1.0 * m.x;                                                                  // tail lamps
}
