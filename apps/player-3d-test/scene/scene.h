// HEM Unleashed. Copyright (C) 2026 Hybrid Elite Mafia. GPL-3.0-or-later.
#pragma once
// The big rig on a wet road at night, drawn with Filament (Apache 2.0). Knows nothing of phones: the app and the preview both use it.
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <hem/visualizer/visuals.h>

namespace filament { class Engine; class Renderer; class SwapChain; }
namespace hem::rig {

using Files = std::function<std::vector<unsigned char>(const std::string&)>;

class Scene {
public:
    Scene(filament::Engine&, const Files&);
    ~Scene();
    void resize(int width, int height);
    // Fingers. dx, dy in parts of the picture height. pinch: 1.1 = ten percent nearer
    void drag(float dx, float dy);
    void pinch(float by);
    void look(float yaw, float pitch, float far);  // straight there, in degrees and meters
    // 3 = everything and never a smaller picture (for still pictures), 2 = everything, 1 = a smaller picture, 0 = smallest and no rain
    void quality(int level);
    int quality() const;
    void step(const visuals::Heard&, bool playing, double dt);
    void draw(filament::Renderer&);  // between beginFrame and endFrame
    float scale() const;             // how big the picture is drawn, 1 = every dot of the screen
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

}  // namespace hem::rig
