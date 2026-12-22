#pragma once

#include <array>
#include <cmath>
#include <string>
#include <vector>

#include <Gorgon/Event.h>
#include <Gorgon/UI/Window.h>
#include <Gorgon/UI/Organizers/Flow.h>
#include <Gorgon/Graphics/Bitmap.h>
#include <Gorgon/Graphics/Layer.h>
#include <Gorgon/Input/Layer.h>
#include <Gorgon/Widgets/Panel.h>
#include <Gorgon/Widgets/Layerbox.h>
#include <Gorgon/Widgets/Button.h>
#include <Gorgon/Widgets/Label.h>
#include <Gorgon/Widgets/Dropdown.h>
#include <Gorgon/Widgets/Numberbox.h>
#include <Gorgon/Widgets/GeometryBoxes.h>
#include <Gorgon/Widgets/Checkbox.h>

namespace UI = Gorgon::UI;
namespace Widgets = Gorgon::Widgets;
namespace Color = Gorgon::Graphics::Color;

using namespace Gorgon::UI::literals;

/**
 * Moire Lab - Pattern Interference & Aliasing Visualiser
 *
 * Interactive computer graphics application built on Gorgon 4.2.
 * Demonstrates geometric primitives, 2D affine transformations (rotation,
 * translation, scaling), spatial frequency interference (Moire patterns),
 * digital sampling, Nyquist aliasing, and 4x4 supersampled anti-aliasing (SSAA).
 *
 * Self-contained inside Application.h and Application.cpp for direct
 * integration with the standard Gorgon Computer Graphics template Main.cpp.
 */
class Application {
public:
    enum class PatternType {
        ParallelLines = 0,
        SquareGrid = 1,
        ConcentricCircles = 2
    };

    enum class BlendMode {
        OpticalMultiply = 0,
        DistinctColors = 1,
        Difference = 2
    };

    enum class RenderMode {
        Aliased1x = 0,
        AntiAliased4x4 = 1,
        SplitComparison = 2
    };

    enum class AnimationMode {
        RotateOverlay = 0,
        TranslateDrift = 1,
        ScalePulse = 2
    };

    struct LayerParams {
        PatternType type = PatternType::ParallelLines;
        float spacing = 12.0f;
        float lineWidth = 4.0f;
        float angleDeg = 0.0f;
        float scale = 1.0f;
        float offsetX = 0.0f;
        float offsetY = 0.0f;
        float cosA = 1.0f;
        float sinA = 0.0f;
    };

    /// Initializes the UI controls, canvas layer, input handlers, and default preset.
    explicit Application(UI::Window &window);

    /// Unregisters the frame animation handler.
    ~Application();

    /// Renders the Moire pattern into the offscreen bitmap and updates the display.
    void Run();

    /// Advances active animation using elapsed frame time in milliseconds.
    void DoFrame(unsigned int delta);

    /// Called when the user closes the window. Returns true to allow closing.
    bool Quit();

    /// Scales the rendered bitmap with nearest-neighbor interpolation and draws it.
    void Redraw();

private:
    /// Builds all sidebar controls and binds change/click events.
    void buildsettingsui();

    /// Applies one of the curated demonstration presets and re-renders.
    void applyPreset(int presetIndex);

    /// Enables or pauses animation and anchors baselines cleanly.
    void setAnimating(bool play);

    /// Updates live resolution, Nyquist limit, and theoretical Moire beat readouts.
    void updateMetricsLabel(int res, const LayerParams &base, const LayerParams &overlay, bool overlayOn);

    /// Reads the current UI state into validated LayerParams structs.
    LayerParams readBaseParams() const;
    LayerParams readOverlayParams() const;

    /// Floating-point modulo that always returns a value in [0, period).
    static float positiveMod(float value, float period);

    /// Shortest distance from coordinate to the nearest repeating stripe center.
    static float distanceToStripe(float coord, float period);

    /// Evaluates whether a continuous world-space point lies inside a pattern stroke.
    static bool evaluatePattern(const LayerParams &layer, float worldX, float worldY);

    /// Maps layer hit booleans into an output RGBA color based on the selected blend mode.
    static Gorgon::Graphics::RGBA combineSample(bool hit1, bool hit2, bool overlayOn, BlendMode blend);

    /// Samples a single pixel using either 1x center-point sampling or 4x4 SSAA.
    Gorgon::Graphics::RGBA samplePixel(
        int px, int py, int res,
        const LayerParams &base, const LayerParams &overlay,
        bool overlayOn, BlendMode blend, bool antiAlias
    ) const;

    /// Formats a float with a fixed number of decimal places.
    static std::string formatFloat(float value, int precision);

    static constexpr float PI = 3.14159265358979323846f;
    static constexpr float WORLD_SIZE = 600.0f;
    static constexpr int BASE_DISPLAY_SIZE = 600;
    static constexpr std::array<int, 6> resolutions = {600, 400, 300, 200, 150, 100};
    static constexpr std::array<int, 6> zoomrates = {1, 2, 3, 4, 6, 8};

    // Layout containers
    Widgets::Panel side;
    UI::Organizers::Flow sideorganizer;
    Widgets::Layerbox layerbox;
    Gorgon::Graphics::Layer targetlayer;
    Gorgon::Input::Layer inputlayer;

    // Action buttons
    Widgets::Button run;
    Widgets::Button save;
    Widgets::Button zoomin;
    Widgets::Button zoomout;
    Widgets::Button rotMinus;
    Widgets::Button rotPlus;
    Widgets::Button resetView;

    // Section labels
    Widgets::Label lblPreset{Widgets::Registry::Label_Bold};
    Widgets::Label lblBase{Widgets::Registry::Label_Bold};
    Widgets::Label lblOverlay{Widgets::Registry::Label_Bold};
    Widgets::Label lblAnim{Widgets::Registry::Label_Bold};
    Widgets::Label lblSampling{Widgets::Registry::Label_Bold};
    Widgets::Label lblMetrics{Widgets::Registry::Label_Bold};

    // Preset selector
    Widgets::DropdownList<std::string> presetDropdown;

    // Base layer controls
    Widgets::DropdownList<std::string> baseType;
    Widgets::Numberbox baseSpacing;
    Widgets::Numberbox baseWidth;
    Widgets::Numberbox baseScale;

    // Overlay layer controls
    Widgets::Checkbox enableOverlay;
    Widgets::DropdownList<std::string> overlayType;
    Widgets::Numberbox overlaySpacing;
    Widgets::Numberbox overlayWidth;
    Widgets::Numberbox overlayAngle;
    Widgets::Numberbox overlayScale;
    Widgets::Pointfbox overlayOffset;

    // Animation controls
    Widgets::Button btnPlayPause;
    Widgets::DropdownList<std::string> animModeDropdown;
    Widgets::Numberbox animSpeed;

    // Sampling & rendering controls
    Widgets::DropdownList<std::string> resDropdown;
    Widgets::DropdownList<std::string> aaDropdown;
    Widgets::DropdownList<std::string> blendDropdown;

    // Telemetry readout labels
    Widgets::Label lblResInfo{Widgets::Registry::Label_Info};
    Widgets::Label lblNyquistInfo{Widgets::Registry::Label_Info};
    Widgets::Label lblMoireInfo{Widgets::Registry::Label_Info};

    // Rendering buffers and interactive state
    Gorgon::Graphics::Bitmap bitmap;
    Gorgon::Graphics::Bitmap displayBitmap;

    int zoom = 0;
    bool updatingUI = false;
    bool isDragging = false;
    Gorgon::Geometry::Point lastDragPos = {0, 0};

    // Animation state
    bool isAnimating = false;
    float animAngle = 0.0f;
    float animPhase = 0.0f;
    Gorgon::Geometry::Pointf animBaseOffset = {0.0f, 0.0f};
    float animBaseScale = 1.0f;
    Gorgon::Event<>::Token frameToken = 0;

    UI::Window &window;
};
