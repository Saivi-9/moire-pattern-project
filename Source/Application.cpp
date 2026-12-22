#include "Application.h"

#include <algorithm>
#include <iomanip>
#include <sstream>

#include <Gorgon/Containers/Image.h>
#include <Gorgon/Graphics/Color.h>
#include <Gorgon/Main.h>
#include <Gorgon/Time.h>
#include <Gorgon/UI/Dialog.h>

constexpr std::array<int, 6> Application::resolutions;
constexpr std::array<int, 6> Application::zoomrates;

namespace {

int getDropdownIndex(const Widgets::DropdownList<std::string> &dd, int fallback = 0) {
    if(!dd.List.HasSelectedItem()) {
        return fallback;
    }
    return static_cast<int>(dd.List.GetSelectedIndex());
}

Application::PatternType indexToPatternType(int idx) {
    switch(idx) {
    case 1:
        return Application::PatternType::SquareGrid;
    case 2:
        return Application::PatternType::ConcentricCircles;
    default:
        return Application::PatternType::ParallelLines;
    }
}

Application::BlendMode indexToBlendMode(int idx) {
    switch(idx) {
    case 1:
        return Application::BlendMode::DistinctColors;
    case 2:
        return Application::BlendMode::Difference;
    default:
        return Application::BlendMode::OpticalMultiply;
    }
}

Application::RenderMode indexToRenderMode(int idx) {
    switch(idx) {
    case 1:
        return Application::RenderMode::AntiAliased4x4;
    case 2:
        return Application::RenderMode::SplitComparison;
    default:
        return Application::RenderMode::Aliased1x;
    }
}

Application::AnimationMode indexToAnimMode(int idx) {
    switch(idx) {
    case 1:
        return Application::AnimationMode::TranslateDrift;
    case 2:
        return Application::AnimationMode::ScalePulse;
    default:
        return Application::AnimationMode::RotateOverlay;
    }
}

} // namespace

std::string Application::formatFloat(float value, int precision) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision) << value;
    return oss.str();
}

float Application::positiveMod(float value, float period) {
    float r = std::fmod(value, period);
    if(r < 0.0f) {
        r += period;
    }
    return r;
}

float Application::distanceToStripe(float coord, float period) {
    float phase = positiveMod(coord + period * 0.5f, period) - period * 0.5f;
    return std::fabs(phase);
}

bool Application::evaluatePattern(const LayerParams &layer, float worldX, float worldY) {
    // Inverse 2D affine transform: World Space -> Pattern Local Space
    // 1) Translate by -offset, 2) Rotate by -angle, 3) Scale by 1 / scale
    const float dx = worldX - layer.offsetX;
    const float dy = worldY - layer.offsetY;
    const float invScale = 1.0f / std::max(layer.scale, 0.05f);

    const float u = (dx * layer.cosA + dy * layer.sinA) * invScale;
    const float v = (-dx * layer.sinA + dy * layer.cosA) * invScale;

    const float period = std::max(layer.spacing, 1.0f);
    const float halfWidth = std::clamp(layer.lineWidth * 0.5f, 0.25f, period * 0.49f);

    switch(layer.type) {
    case PatternType::ParallelLines:
        return distanceToStripe(u, period) <= halfWidth;
    case PatternType::SquareGrid:
        return distanceToStripe(u, period) <= halfWidth ||
               distanceToStripe(v, period) <= halfWidth;
    case PatternType::ConcentricCircles: {
        const float radius = std::sqrt(u * u + v * v);
        return distanceToStripe(radius, period) <= halfWidth;
    }
    }

    return false;
}

Gorgon::Graphics::RGBA Application::combineSample(
    bool hit1, bool hit2, bool overlayOn, BlendMode blend
) {
    if(!overlayOn) {
        return hit1
            ? Gorgon::Graphics::RGBA(18, 18, 22, 255)
            : Gorgon::Graphics::RGBA(248, 248, 248, 255);
    }

    switch(blend) {
    case BlendMode::OpticalMultiply:
        if(hit1 && hit2) {
            // Double-ink intersection appears slightly darker than a single stroke
            return Gorgon::Graphics::RGBA(10, 10, 12, 255);
        }
        if(hit1 || hit2) {
            return Gorgon::Graphics::RGBA(40, 40, 45, 255);
        }
        return Gorgon::Graphics::RGBA(248, 248, 248, 255);

    case BlendMode::DistinctColors:
        if(hit1 && hit2) {
            return Gorgon::Graphics::RGBA(20, 16, 48, 255);
        }
        if(hit1) {
            return Gorgon::Graphics::RGBA(28, 78, 156, 255);
        }
        if(hit2) {
            return Gorgon::Graphics::RGBA(188, 42, 58, 255);
        }
        return Gorgon::Graphics::RGBA(248, 248, 250, 255);

    case BlendMode::Difference:
        return (hit1 != hit2)
            ? Gorgon::Graphics::RGBA(25, 25, 32, 255)
            : Gorgon::Graphics::RGBA(245, 245, 245, 255);
    }

    return Gorgon::Graphics::RGBA(248, 248, 248, 255);
}

Gorgon::Graphics::RGBA Application::samplePixel(
    int px, int py, int res,
    const LayerParams &base, const LayerParams &overlay,
    bool overlayOn, BlendMode blend, bool antiAlias
) const {
    const float invRes = 1.0f / static_cast<float>(res);

    if(!antiAlias) {
        // 1x center-point sampling (reveals aliasing when pattern frequency exceeds Nyquist limit)
        const float wx = ((static_cast<float>(px) + 0.5f) * invRes - 0.5f) * WORLD_SIZE;
        const float wy = ((static_cast<float>(py) + 0.5f) * invRes - 0.5f) * WORLD_SIZE;

        const bool hit1 = evaluatePattern(base, wx, wy);
        const bool hit2 = overlayOn ? evaluatePattern(overlay, wx, wy) : false;
        return combineSample(hit1, hit2, overlayOn, blend);
    }

    // 4x4 Supersampled Anti-Aliasing (16 regular subpixel samples averaged per pixel)
    constexpr int SAMPLES = 4;
    constexpr int TOTAL_SAMPLES = SAMPLES * SAMPLES;
    int sumR = 0;
    int sumG = 0;
    int sumB = 0;

    for(int sy = 0; sy < SAMPLES; ++sy) {
        const float fy = static_cast<float>(py) + (static_cast<float>(sy) + 0.5f) / static_cast<float>(SAMPLES);
        const float wy = (fy * invRes - 0.5f) * WORLD_SIZE;

        for(int sx = 0; sx < SAMPLES; ++sx) {
            const float fx = static_cast<float>(px) + (static_cast<float>(sx) + 0.5f) / static_cast<float>(SAMPLES);
            const float wx = (fx * invRes - 0.5f) * WORLD_SIZE;

            const bool hit1 = evaluatePattern(base, wx, wy);
            const bool hit2 = overlayOn ? evaluatePattern(overlay, wx, wy) : false;
            const auto col = combineSample(hit1, hit2, overlayOn, blend);

            sumR += static_cast<int>(col.R);
            sumG += static_cast<int>(col.G);
            sumB += static_cast<int>(col.B);
        }
    }

    const int r = (sumR + TOTAL_SAMPLES / 2) / TOTAL_SAMPLES;
    const int g = (sumG + TOTAL_SAMPLES / 2) / TOTAL_SAMPLES;
    const int b = (sumB + TOTAL_SAMPLES / 2) / TOTAL_SAMPLES;

    return Gorgon::Graphics::RGBA(
        static_cast<Gorgon::Byte>(std::clamp(r, 0, 255)),
        static_cast<Gorgon::Byte>(std::clamp(g, 0, 255)),
        static_cast<Gorgon::Byte>(std::clamp(b, 0, 255)),
        255
    );
}

Application::LayerParams Application::readBaseParams() const {
    LayerParams p;
    p.type = indexToPatternType(getDropdownIndex(baseType, 0));
    p.spacing = std::max(1.0f, static_cast<float>(baseSpacing));
    p.lineWidth = std::clamp(static_cast<float>(baseWidth), 0.5f, p.spacing * 0.98f);
    p.angleDeg = 0.0f;
    p.scale = std::max(0.05f, static_cast<float>(baseScale));
    p.offsetX = 0.0f;
    p.offsetY = 0.0f;
    p.cosA = 1.0f;
    p.sinA = 0.0f;
    return p;
}

Application::LayerParams Application::readOverlayParams() const {
    LayerParams p;
    p.type = indexToPatternType(getDropdownIndex(overlayType, 0));
    p.spacing = std::max(1.0f, static_cast<float>(overlaySpacing));
    p.lineWidth = std::clamp(static_cast<float>(overlayWidth), 0.5f, p.spacing * 0.98f);
    p.angleDeg = static_cast<float>(overlayAngle);
    p.scale = std::max(0.05f, static_cast<float>(overlayScale));

    const Gorgon::Geometry::Pointf off = static_cast<Gorgon::Geometry::Pointf>(overlayOffset);
    p.offsetX = off.X;
    p.offsetY = off.Y;

    const float rad = p.angleDeg * (PI / 180.0f);
    p.cosA = std::cos(rad);
    p.sinA = std::sin(rad);
    return p;
}

void Application::updateMetricsLabel(
    int res, const LayerParams &base, const LayerParams &overlay, bool overlayOn
) {
    const float pixelSize = WORLD_SIZE / static_cast<float>(res);
    const float nyquistPeriod = 2.0f * pixelSize;

    const float effBase = base.spacing * base.scale;
    const float effOver = overlay.spacing * overlay.scale;
    const bool aliasingWarning =
        (effBase < nyquistPeriod) || (overlayOn && effOver < nyquistPeriod);

    lblResInfo.Text =
        "Res: " + std::to_string(res) + "x" + std::to_string(res) +
        " | Step: " + formatFloat(pixelSize, 2) + " u/px" +
        " | Zoom: " + std::to_string(zoomrates[zoom]) + "x";

    lblNyquistInfo.Text =
        "Nyquist min period: " + formatFloat(nyquistPeriod, 2) + " u" +
        (aliasingWarning ? " [ALIASING!]" : " [OK]");

    const bool linearPair =
        overlayOn &&
        base.type != PatternType::ConcentricCircles &&
        overlay.type != PatternType::ConcentricCircles;

    if(linearPair) {
        const float theta = overlay.angleDeg * (PI / 180.0f);
        const float f1 = 1.0f / effBase;
        const float f2 = 1.0f / effOver;
        const float dkx = f1 - f2 * std::cos(theta);
        const float dky = -f2 * std::sin(theta);
        const float dk = std::sqrt(dkx * dkx + dky * dky);

        if(dk < 1e-4f) {
            lblMoireInfo.Text = "Moire beat: Inf (matched)";
        }
        else {
            const float beatPeriod = 1.0f / dk;
            lblMoireInfo.Text = "Moire beat: " + formatFloat(beatPeriod, 1) + " u";
        }
    }
    else {
        lblMoireInfo.Text = "Drag canvas to shift Overlay";
    }
}

void Application::applyPreset(int presetIndex) {
    updatingUI = true;

    switch(presetIndex) {
    case 0: // Small-Angle Line Moire
        baseType.SetSelectedIndex(0);
        baseSpacing = 12.0f;
        baseWidth = 4.0f;
        baseScale = 1.0f;
        enableOverlay = true;
        overlayType.SetSelectedIndex(0);
        overlaySpacing = 12.0f;
        overlayWidth = 4.0f;
        overlayAngle = 5.0f;
        overlayScale = 1.0f;
        overlayOffset = {0.0f, 0.0f};
        resDropdown.SetSelectedIndex(0); // 600x600
        aaDropdown.SetSelectedIndex(0);  // Aliased 1x
        blendDropdown.SetSelectedIndex(0); // Optical Multiply
        zoom = 0;
        break;

    case 1: // Frequency-Beat Grid Moire
        baseType.SetSelectedIndex(1);
        baseSpacing = 12.0f;
        baseWidth = 3.5f;
        baseScale = 1.0f;
        enableOverlay = true;
        overlayType.SetSelectedIndex(1);
        overlaySpacing = 13.2f;
        overlayWidth = 3.5f;
        overlayAngle = 0.0f;
        overlayScale = 1.0f;
        overlayOffset = {0.0f, 0.0f};
        resDropdown.SetSelectedIndex(0); // 600x600
        aaDropdown.SetSelectedIndex(0);  // Aliased 1x
        blendDropdown.SetSelectedIndex(0); // Optical Multiply
        zoom = 0;
        break;

    case 2: // Rotated Grid (Color Layers)
        baseType.SetSelectedIndex(1);
        baseSpacing = 14.0f;
        baseWidth = 4.0f;
        baseScale = 1.0f;
        enableOverlay = true;
        overlayType.SetSelectedIndex(1);
        overlaySpacing = 14.0f;
        overlayWidth = 4.0f;
        overlayAngle = 7.5f;
        overlayScale = 1.0f;
        overlayOffset = {0.0f, 0.0f};
        resDropdown.SetSelectedIndex(0); // 600x600
        aaDropdown.SetSelectedIndex(1);  // Anti-Aliased 4x4
        blendDropdown.SetSelectedIndex(1); // Distinct Colors
        zoom = 0;
        break;

    case 3: // Concentric Rings Moire
        baseType.SetSelectedIndex(2);
        baseSpacing = 12.0f;
        baseWidth = 4.0f;
        baseScale = 1.0f;
        enableOverlay = true;
        overlayType.SetSelectedIndex(2);
        overlaySpacing = 12.0f;
        overlayWidth = 4.0f;
        overlayAngle = 0.0f;
        overlayScale = 1.0f;
        overlayOffset = {36.0f, 0.0f};
        resDropdown.SetSelectedIndex(0); // 600x600
        aaDropdown.SetSelectedIndex(1);  // Anti-Aliased 4x4
        blendDropdown.SetSelectedIndex(0); // Optical Multiply
        zoom = 0;
        break;

    case 4: // Aliasing vs SSAA Split
        baseType.SetSelectedIndex(0);
        baseSpacing = 5.5f;
        baseWidth = 2.2f;
        baseScale = 1.0f;
        enableOverlay = true;
        overlayType.SetSelectedIndex(0);
        overlaySpacing = 5.5f;
        overlayWidth = 2.2f;
        overlayAngle = 14.0f;
        overlayScale = 1.0f;
        overlayOffset = {0.0f, 0.0f};
        resDropdown.SetSelectedIndex(3); // 200x200
        aaDropdown.SetSelectedIndex(2);  // Split Comparison
        blendDropdown.SetSelectedIndex(0); // Optical Multiply
        zoom = 0;
        break;

    case 5: // Nyquist Violation (Low Res)
        baseType.SetSelectedIndex(1);
        baseSpacing = 8.0f;
        baseWidth = 3.0f;
        baseScale = 1.0f;
        enableOverlay = false;
        overlayType.SetSelectedIndex(1);
        overlaySpacing = 8.0f;
        overlayWidth = 3.0f;
        overlayAngle = 0.0f;
        overlayScale = 1.0f;
        overlayOffset = {0.0f, 0.0f};
        resDropdown.SetSelectedIndex(5); // 100x100
        aaDropdown.SetSelectedIndex(2);  // Split Comparison
        blendDropdown.SetSelectedIndex(0); // Optical Multiply
        zoom = 0;
        break;

    case 6: // Animated Moire Sweep
        baseType.SetSelectedIndex(1);
        baseSpacing = 12.0f;
        baseWidth = 3.5f;
        baseScale = 1.0f;
        enableOverlay = true;
        overlayType.SetSelectedIndex(1);
        overlaySpacing = 12.0f;
        overlayWidth = 3.5f;
        overlayAngle = 2.0f;
        overlayScale = 1.0f;
        overlayOffset = {0.0f, 0.0f};
        resDropdown.SetSelectedIndex(1);   // 400x400 for smooth real-time FPS
        aaDropdown.SetSelectedIndex(0);    // Aliased 1x
        blendDropdown.SetSelectedIndex(1); // Distinct Colors
        animModeDropdown.SetSelectedIndex(0); // Rotate Overlay
        animSpeed = 3.0f;
        zoom = 0;
        break;

    default:
        break;
    }

    updatingUI = false;
    setAnimating(presetIndex == 6);
    Run();
}

void Application::setAnimating(bool play) {
    isAnimating = play;
    btnPlayPause.Text = play ? "Pause" : "Play";

    if(play) {
        animAngle = static_cast<float>(overlayAngle);
        animPhase = 0.0f;
        animBaseOffset = static_cast<Gorgon::Geometry::Pointf>(overlayOffset);
        animBaseScale = std::max(0.05f, static_cast<float>(overlayScale));
    }
}

void Application::DoFrame(unsigned int delta) {
    if(!isAnimating || isDragging || !enableOverlay.GetState()) {
        return;
    }

    // Clamp delta time to avoid jumps after moving the window or closing dialogs
    const float dt = std::min(static_cast<float>(delta) / 1000.0f, 0.05f);
    if(dt <= 0.0f) {
        return;
    }

    const float speed = static_cast<float>(animSpeed);
    const AnimationMode mode = indexToAnimMode(getDropdownIndex(animModeDropdown, 0));

    updatingUI = true;
    switch(mode) {
    case AnimationMode::RotateOverlay:
        animAngle += speed * dt;
        animAngle = positiveMod(animAngle + 180.0f, 360.0f) - 180.0f;
        overlayAngle = std::round(animAngle * 100.0f) / 100.0f;
        break;

    case AnimationMode::TranslateDrift: {
        animPhase += speed * 0.4f * dt;
        const float dx = 45.0f * std::sin(animPhase);
        const float dy = 20.0f * std::sin(animPhase * 0.5f);
        overlayOffset = {
            std::round((animBaseOffset.X + dx) * 10.0f) / 10.0f,
            std::round((animBaseOffset.Y + dy) * 10.0f) / 10.0f
        };
        break;
    }

    case AnimationMode::ScalePulse: {
        animPhase += speed * 0.5f * dt;
        const float s = std::max(0.2f, animBaseScale * (1.0f + 0.15f * std::sin(animPhase)));
        overlayScale = std::round(s * 1000.0f) / 1000.0f;
        break;
    }
    }
    updatingUI = false;

    Run();
}

void Application::buildsettingsui() {
    lblPreset.Text = "Demo Presets";
    lblBase.Text = "Base Pattern";
    lblOverlay.Text = "Overlay Pattern";
    lblAnim.Text = "Animation";
    lblSampling.Text = "Sampling & Rendering";
    lblMetrics.Text = "Live Metrics";

    // Presets
    presetDropdown.List.Add("Small-Angle Line Moire");
    presetDropdown.List.Add("Frequency-Beat Grid Moire");
    presetDropdown.List.Add("Rotated Grid (Color Layers)");
    presetDropdown.List.Add("Concentric Rings Moire");
    presetDropdown.List.Add("Aliasing vs SSAA Split");
    presetDropdown.List.Add("Nyquist Violation (Low Res)");
    presetDropdown.List.Add("Animated Moire Sweep");
    presetDropdown.SetSelectedIndex(0);

    // Base pattern options
    baseType.List.Add("Parallel Lines");
    baseType.List.Add("Square Grid");
    baseType.List.Add("Concentric Circles");
    baseType.SetSelectedIndex(0);
    baseSpacing = 12.0f;
    baseWidth = 4.0f;
    baseScale = 1.0f;

    // Overlay pattern options
    enableOverlay.Text = "Enable Overlay";
    enableOverlay = true;
    overlayType.List.Add("Parallel Lines");
    overlayType.List.Add("Square Grid");
    overlayType.List.Add("Concentric Circles");
    overlayType.SetSelectedIndex(0);
    overlaySpacing = 12.0f;
    overlayWidth = 4.0f;
    overlayAngle = 5.0f;
    overlayScale = 1.0f;
    overlayOffset = {0.0f, 0.0f};

    // Resolution options
    for(int r : resolutions) {
        resDropdown.List.Add(std::to_string(r) + " x " + std::to_string(r));
    }
    resDropdown.SetSelectedIndex(0);

    // Anti-aliasing / comparison mode options
    aaDropdown.List.Add("Aliased (1x Point)");
    aaDropdown.List.Add("Anti-Aliased (4x4 SSAA)");
    aaDropdown.List.Add("Split (1x | 4x4 SSAA)");
    aaDropdown.SetSelectedIndex(0);

    // Blend mode options
    blendDropdown.List.Add("Optical Multiply");
    blendDropdown.List.Add("Distinct Colors");
    blendDropdown.List.Add("Difference (XOR)");
    blendDropdown.SetSelectedIndex(0);

    // Quick rotation / view buttons
    rotMinus.Text = "-1 deg";
    rotMinus.SetWidth(4);
    rotPlus.Text = "+1 deg";
    rotPlus.SetWidth(4);
    resetView.Text = "Reset";
    resetView.SetWidth(5);

    // Animation controls
    btnPlayPause.Text = "Play";
    btnPlayPause.SetWidth(5);
    animModeDropdown.List.Add("Rotate Overlay");
    animModeDropdown.List.Add("Translate Drift");
    animModeDropdown.List.Add("Scale Pulse");
    animModeDropdown.SetSelectedIndex(0);
    animSpeed = 3.0f;

    // Bind live update events
    auto triggerRun = [this]() {
        if(!updatingUI) {
            Run();
        }
    };

    presetDropdown.ChangedEvent.Register([this](long idx) {
        if(!updatingUI && idx >= 0) {
            applyPreset(static_cast<int>(idx));
        }
    });

    baseType.ChangedEvent.Register([triggerRun](long) { triggerRun(); });
    baseSpacing.ChangedEvent.Register([triggerRun](const float &) { triggerRun(); });
    baseWidth.ChangedEvent.Register([triggerRun](const float &) { triggerRun(); });
    baseScale.ChangedEvent.Register([triggerRun](const float &) { triggerRun(); });

    enableOverlay.ChangedEvent.Register([triggerRun](bool) { triggerRun(); });
    overlayType.ChangedEvent.Register([triggerRun](long) { triggerRun(); });
    overlaySpacing.ChangedEvent.Register([triggerRun](const float &) { triggerRun(); });
    overlayWidth.ChangedEvent.Register([triggerRun](const float &) { triggerRun(); });
    overlayAngle.ChangedEvent.Register([triggerRun](const float &) { triggerRun(); });
    overlayScale.ChangedEvent.Register([triggerRun](const float &) { triggerRun(); });
    overlayOffset.ChangedEvent.Register([triggerRun](const Gorgon::Geometry::Pointf &) { triggerRun(); });

    resDropdown.ChangedEvent.Register([triggerRun](long) { triggerRun(); });
    aaDropdown.ChangedEvent.Register([triggerRun](long) { triggerRun(); });
    blendDropdown.ChangedEvent.Register([triggerRun](long) { triggerRun(); });

    btnPlayPause.ClickEvent.Register([this]() {
        setAnimating(!isAnimating);
    });

    animModeDropdown.ChangedEvent.Register([this](long) {
        if(!updatingUI && isAnimating) {
            setAnimating(true);
        }
    });

    rotMinus.ClickEvent.Register([this]() {
        updatingUI = true;
        overlayAngle = static_cast<float>(overlayAngle) - 1.0f;
        animAngle = static_cast<float>(overlayAngle);
        updatingUI = false;
        Run();
    });

    rotPlus.ClickEvent.Register([this]() {
        updatingUI = true;
        overlayAngle = static_cast<float>(overlayAngle) + 1.0f;
        animAngle = static_cast<float>(overlayAngle);
        updatingUI = false;
        Run();
    });

    resetView.ClickEvent.Register([this]() {
        setAnimating(false);
        updatingUI = true;
        overlayOffset = {0.0f, 0.0f};
        zoom = 0;
        updatingUI = false;
        Run();
    });

    // Arrange controls in the sidebar flow organizer (13 units wide)
    sideorganizer
        << run << save << zoomin << zoomout << sideorganizer.Break
        << 13 << lblPreset << sideorganizer.Break
        << 13 << presetDropdown << sideorganizer.Break

        << 13 << lblBase << sideorganizer.Break
        << 5 << "Type"    << 8 << baseType    << sideorganizer.Break
        << 5 << "Spacing" << 8 << baseSpacing << sideorganizer.Break
        << 5 << "Width"   << 8 << baseWidth   << sideorganizer.Break
        << 5 << "Scale"   << 8 << baseScale   << sideorganizer.Break

        << 13 << lblOverlay << sideorganizer.Break
        << 13 << enableOverlay << sideorganizer.Break
        << 5 << "Type"    << 8 << overlayType    << sideorganizer.Break
        << 5 << "Spacing" << 8 << overlaySpacing << sideorganizer.Break
        << 5 << "Width"   << 8 << overlayWidth   << sideorganizer.Break
        << 5 << "Angle"   << 8 << overlayAngle   << sideorganizer.Break
        << rotMinus << rotPlus << resetView << sideorganizer.Break
        << 5 << "Scale"   << 8 << overlayScale   << sideorganizer.Break
        << 5 << "Offset"  << 8 << overlayOffset  << sideorganizer.Break

        << 13 << lblAnim << sideorganizer.Break
        << 5 << btnPlayPause << 8 << animModeDropdown << sideorganizer.Break
        << 5 << "Speed" << 8 << animSpeed << sideorganizer.Break

        << 13 << lblSampling << sideorganizer.Break
        << 5 << "Res"    << 8 << resDropdown   << sideorganizer.Break
        << 5 << "Render" << 8 << aaDropdown    << sideorganizer.Break
        << 5 << "Blend"  << 8 << blendDropdown << sideorganizer.Break

        << 13 << lblMetrics << sideorganizer.Break
        << 13 << lblResInfo << sideorganizer.Break
        << 13 << lblNyquistInfo << sideorganizer.Break
        << 13 << lblMoireInfo << sideorganizer.Break
    ;
}

void Application::Run() {
    const int resIdx = std::clamp(
        getDropdownIndex(resDropdown, 0),
        0,
        static_cast<int>(resolutions.size()) - 1
    );
    const int res = resolutions[resIdx];

    const RenderMode renderMode = indexToRenderMode(getDropdownIndex(aaDropdown, 0));
    const BlendMode blendMode = indexToBlendMode(getDropdownIndex(blendDropdown, 0));
    const bool overlayOn = enableOverlay.GetState();

    const LayerParams base = readBaseParams();
    const LayerParams overlay = readOverlayParams();

    if(!bitmap.HasData() || bitmap.GetWidth() != res || bitmap.GetHeight() != res) {
        bitmap.Resize(res, res, Gorgon::Graphics::ColorMode::RGBA);
    }

    const int splitX = res / 2;
    const Gorgon::Graphics::RGBA dividerColor(220, 60, 40, 255);

    for(int y = 0; y < res; ++y) {
        for(int x = 0; x < res; ++x) {
            if(renderMode == RenderMode::SplitComparison && x == splitX) {
                bitmap.SetRGBAAt(x, y, dividerColor);
                continue;
            }

            const bool useAA =
                (renderMode == RenderMode::AntiAliased4x4) ||
                (renderMode == RenderMode::SplitComparison && x > splitX);

            const auto color = samplePixel(x, y, res, base, overlay, overlayOn, blendMode, useAA);
            bitmap.SetRGBAAt(x, y, color);
        }
    }

    updateMetricsLabel(res, base, overlay, overlayOn);
    Redraw();
}

void Application::Redraw() {
    targetlayer.Clear();

    if(!bitmap.HasData()) {
        return;
    }

    const int targetSize = BASE_DISPLAY_SIZE * zoomrates[zoom];
    // Use NearestNeighbor so low-resolution sampling pixels remain crisp squares.
    if(targetSize == bitmap.GetWidth() && targetSize == bitmap.GetHeight()) {
        displayBitmap = bitmap.Duplicate();
    }
    else {
        displayBitmap = bitmap.Scale(
            targetSize,
            targetSize,
            Gorgon::Containers::InterpolationMethod::NearestNeighbor
        );
    }

    // Draw subtle pixel grid lines when each rendered sample spans at least 6 display pixels
    const int res = std::max(1, bitmap.GetWidth());
    const int blockSize = targetSize / res;
    if(blockSize >= 6) {
        for(int y = 0; y < targetSize; ++y) {
            const bool yLine = (y % blockSize == 0);
            for(int x = 0; x < targetSize; ++x) {
                if(yLine || (x % blockSize == 0)) {
                    auto c = displayBitmap.GetRGBAAt(x, y);
                    const int r = static_cast<int>(c.R) / 2 + 64;
                    const int g = static_cast<int>(c.G) / 2 + 64;
                    const int b = static_cast<int>(c.B) / 2 + 64;
                    displayBitmap.SetRGBAAt(
                        x, y,
                        Gorgon::Graphics::RGBA(
                            static_cast<Gorgon::Byte>(std::clamp(r, 0, 255)),
                            static_cast<Gorgon::Byte>(std::clamp(g, 0, 255)),
                            static_cast<Gorgon::Byte>(std::clamp(b, 0, 255)),
                            255
                        )
                    );
                }
            }
        }
    }

    displayBitmap.Prepare();

    const int lw = std::max(0, targetlayer.GetCalculatedSize().Width);
    const int lh = std::max(0, targetlayer.GetCalculatedSize().Height);
    const int drawX = (lw > targetSize) ? (lw - targetSize) / 2 : 0;
    const int drawY = (lh > targetSize) ? (lh - targetSize) / 2 : 0;

    displayBitmap.Draw(targetlayer, drawX, drawY);
}

Application::Application(UI::Window &window) :
    window(window)
{
    window.Add(side);
    side.SetInteriorWidth(13_u);
    side.SetHeight(100_perc);
    side.EnableScroll(true, false);
    side.AttachOrganizer(sideorganizer);

    window.AddNextTo(layerbox);
    layerbox.SetWidth(UI::Pixels(std::max(0, window.GetInteriorSize().Width - layerbox.GetCurrentLocation().X)));
    layerbox.SetHeight(100_perc);

    window.ResizedEvent.Register([this]() {
        const int remaining = std::max(0, this->window.GetInteriorSize().Width - layerbox.GetCurrentLocation().X);
        layerbox.SetWidth(UI::Pixels(remaining));
        Redraw();
    });

    layerbox.GetLayer().Add(targetlayer);
    layerbox.GetLayer().Add(inputlayer);

    // Interactive mouse dragging to translate the overlay pattern in world space
    inputlayer.SetDown([this](Gorgon::Geometry::Point location, Gorgon::Input::Mouse::Button btn) {
        if(btn == Gorgon::Input::Mouse::Button::Left) {
            isDragging = true;
            lastDragPos = location;
        }
    });

    inputlayer.SetUp([this](Gorgon::Geometry::Point, Gorgon::Input::Mouse::Button btn) {
        if(btn == Gorgon::Input::Mouse::Button::Left) {
            isDragging = false;
        }
    });

    inputlayer.SetMove([this](Gorgon::Geometry::Point location) {
        if(!isDragging || !enableOverlay.GetState()) {
            return;
        }

        const Gorgon::Geometry::Point delta = location - lastDragPos;
        lastDragPos = location;

        const float displaySize = static_cast<float>(BASE_DISPLAY_SIZE * zoomrates[zoom]);
        const float worldPerScreenPx = WORLD_SIZE / std::max(displaySize, 1.0f);

        const Gorgon::Geometry::Pointf cur = static_cast<Gorgon::Geometry::Pointf>(overlayOffset);
        updatingUI = true;
        overlayOffset = {
            cur.X + static_cast<float>(delta.X) * worldPerScreenPx,
            cur.Y + static_cast<float>(delta.Y) * worldPerScreenPx
        };
        updatingUI = false;
        Run();
    });

    run.Text = "Render";
    window.SetDefault(run);
    run.SetWidth(3);
    run.ClickEvent.Register(*this, &Application::Run);

    save.Text = "Save";
    save.SetWidth(3);
    save.ClickEvent.Register([this]() {
        if(!displayBitmap.HasData()) {
            UI::ShowMessage("Save", "Nothing to save yet.");
            return;
        }

        UI::Input<std::string>("Save PNG", "Enter filename", [this](std::string fname) {
            if(fname.empty()) {
                return;
            }
            if(fname.find_first_of('.') == std::string::npos) {
                fname += ".png";
            }

            if(!displayBitmap.Export(fname)) {
                UI::ShowMessage("Save", "Save failed. Check write permissions for the current directory.");
            }
        });
    });

    zoomin.Text = "Zoom+";
    zoomin.SetWidth(3);
    zoomin.ClickEvent.Register([this]() {
        if(zoom < static_cast<int>(zoomrates.size()) - 1) {
            zoom++;
            Run();
        }
    });

    zoomout.Text = "Zoom-";
    zoomout.SetWidth(3);
    zoomout.ClickEvent.Register([this]() {
        if(zoom > 0) {
            zoom--;
            Run();
        }
    });

    buildsettingsui();
    layerbox.Refresh();
    applyPreset(0);

    window.DestroyedEvent.Register([this]() {
        setAnimating(false);
        this->window.Quit();
    });

    frameToken = Gorgon::BeforeFrameEvent.Register([this]() {
        this->DoFrame(Gorgon::Time::DeltaTime());
    });
}

Application::~Application() {
    if(frameToken != 0) {
        Gorgon::BeforeFrameEvent.Unregister(frameToken);
        frameToken = 0;
    }
}

bool Application::Quit() {
    setAnimating(false);
    window.Quit();
    return true;
}
