// The toolbar Mii in 3D on the console: the browser's own body, book and animations, read once from
// its title folder on a thread of its own, drawn each frame into an offscreen picture of their own
// that the shell's layer puts where the 2D Mii goes. Anything that goes wrong, from missing files to
// a GX2 allocation or a bad frame, turns it off for the rest of the run, and the shell goes back to
// the 2D Mii.
//
// The pass draws on the frames' thread with the GPU held: one clear of color and depth, the outline
// (the back faces pushed out along their normals), then the body, the book and the face picture, 3
// draws a frame, none while the figure is off the screen.

#pragma once

#include "MiiFigure.h"
#include "Scene.h"
#include "Screen.h"

#include <atomic>
#include <gx2/surface.h>
#include <gx2/texture.h>
#include <gx2/sampler.h>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <whb/gfx.h>

namespace BiscottiWeb {

class Mii3D : public Present::Screen::Pass {
public:
    enum class State {
        // Reading and parsing the files, or waiting for the first frame to set up the GPU.
        Loading,
        // Drawing, into texture().
        Drawing,
        // Off for the rest of the run; the shell draws the 2D Mii.
        Off,
    };

    // face is the account's picture as GetMiiImageEx gives it, which the figure copies.
    Mii3D(Present::Screen&, const Image& face, MiiBodyFiles::Body, uint32_t favorite, const MiiFigureFit&);
    ~Mii3D() override;

    Mii3D(const Mii3D&) = delete;
    Mii3D& operator=(const Mii3D&) = delete;

    // Starts reading the files on a thread of its own.
    void start();

    // On the thread that drives the page, once a loop: hands the pass to the screen once the files
    // are in, takes it back once it's off, and logs what the other threads have to say. The state
    // after that.
    State poll();
    // The texture the layer samples, the size it's drawn at and where the toolbar's N_AnimMii
    // point is in it.
    Present::TextureId texture() const { return m_textureId.load(); }
    const MiiFigureView& view() const { return m_view; }

    // The shell's events, from the thread that drives the page.
    void shown(bool on, double now);
    void bookButton(double now);
    void bookClosed(double now);

    unsigned draw() override;

private:
    void load();
    bool setUpGPU(std::string& why);
    void freeGPU();
    // Turns the figure off with one line for the log. From any thread.
    void turnOff(const std::string& line);
    void say(const std::string& line);

    Present::Screen& m_screen;
    Image m_face;
    MiiBodyFiles::Body m_body;
    uint32_t m_favorite;
    MiiFigureFit m_fit;
    MiiFigureView m_view;

    std::thread m_loader;
    // Set by the loader once the files and the mesh are in, read by poll() and the pass after.
    std::atomic<bool> m_loaded { false };
    std::atomic<bool> m_off { false };
    std::atomic<Present::TextureId> m_textureId { 0 };
    bool m_passSet { false };
    MiiBodyFiles m_files;
    MiiFigureMesh m_mesh;

    // The shell's events and the lines for the log, from any thread, under m_lock.
    std::mutex m_lock;
    MiiFigureScript m_script;
    std::vector<std::string> m_lines;

    // The frames' thread only, once set up.
    bool m_gpuTried { false };
    bool m_gpuReady { false };
    GX2Texture m_target { };
    GX2ColorBuffer m_color { };
    GX2DepthBuffer m_depth { };
    GX2Texture m_faceTexture { };
    GX2Sampler m_sampler { };
    WHBGfxShaderGroup m_shader { };
    bool m_shaderLoaded { false };
    uint32_t m_viewRegister { 0 };
    uint32_t m_paintsRegister { 0 };
    uint32_t m_paletteRegister { 0 };
    GX2ContextState* m_context { nullptr };
    MiiFigureVertex* m_vertices { nullptr };
    uint16_t* m_indices { nullptr };
    MiiBodyFiles::Pose m_pose;
    MiiFigureUniforms m_uniforms;
    // What the pass has cost since the last stats line: frames, and the CPU's microseconds posing
    // and sending them, in all and the most in one.
    unsigned m_frames { 0 };
    unsigned m_draws { 0 };
    uint64_t m_micros { 0 };
    uint32_t m_mostMicros { 0 };
    unsigned m_statsDue { 120 };
};

} // namespace BiscottiWeb
