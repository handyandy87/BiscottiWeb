#include "DialogMotion.h"

#include "DialogBase.h"
#include "MaskBlack.h"

#include <algorithm>
#include <cmath>

namespace BiscottiWeb {

namespace {

constexpr double kFramesPerMs = 60 / 1000.0;

namespace D = browser_ui::DialogBase;
namespace M = browser_ui::MaskBlack;

cairo_t* cleared(cairo_surface_t* surface)
{
    cairo_t* cr = cairo_create(surface);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    return cr;
}

} // namespace

DialogMotion::DialogMotion(int width, int height)
    : m_width(width)
    , m_height(height)
    , m_panel(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height))
    , m_contents(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height))
    , m_base(D::kLayout)
    , m_mask(M::kLayout)
{
}

DialogMotion::~DialogMotion()
{
    cairo_surface_destroy(m_panel);
    cairo_surface_destroy(m_contents);
}

cairo_t* DialogMotion::panel()
{
    return cleared(m_panel);
}

cairo_t* DialogMotion::contents()
{
    return cleared(m_contents);
}

void DialogMotion::start(Kind kind, double now)
{
    m_kind = kind;
    m_start = now;
    auto& animations = m_base.layout().animations;
    auto& masks = m_mask.layout().animations;
    int base = kind == Kind::In ? D::Anim_In : kind == Kind::OutYes ? D::Anim_OutYes : D::Anim_OutNo;
    int mask = kind == Kind::In ? M::Anim_In : M::Anim_Out;
    m_frames = std::max<float>(animations[base].frames, masks[mask].frames);
    m_frame = m_on ? 0 : m_frames;
}

bool DialogMotion::showing() const
{
    return m_kind == Kind::In || moving();
}

bool DialogMotion::opening(double now) const
{
    return m_on && m_kind == Kind::In && (now - m_start) * kFramesPerMs < m_base.layout().animations[D::Anim_In].frames;
}

void DialogMotion::composite(cairo_t* cr, double now)
{
    float frame = m_on ? std::min<float>((now - m_start) * kFramesPerMs, m_frames) : m_frames;
    m_frame = frame;
    if (m_kind != Kind::In && frame >= m_frames)
        return;
    int base = m_kind == Kind::In ? D::Anim_In : m_kind == Kind::OutYes ? D::Anim_OutYes : D::Anim_OutNo;
    m_base.reset();
    m_base.animate(base, std::min<float>(frame, m_base.layout().animations[base].frames));
    int mask = m_kind == Kind::In ? M::Anim_In : M::Anim_Out;
    m_mask.reset();
    m_mask.animate(mask, std::min<float>(frame, m_mask.layout().animations[mask].frames));

    // The dim covers the whole GamePad, bars and all.
    cairo_set_source_rgba(cr, 0, 0, 0, m_mask.alpha(M::P_Mask) / 255);
    cairo_paint(cr);
    paintLayer(cr, m_panel, m_base.scaleX(D::N_Base), m_base.rotationX(D::N_Base), m_base.alpha(D::N_Base) / 255);
    paintLayer(cr, m_contents, m_base.scaleX(D::N_Contents), m_base.rotationX(D::N_Contents), m_base.alpha(D::N_Contents) / 255);
}

void DialogMotion::paintLayer(cairo_t* cr, cairo_surface_t* layer, double scale, double tiltDegrees, double alpha)
{
    if (alpha <= 0)
        return;
    cairo_save(cr);
    cairo_translate(cr, m_width / 2.0, m_height / 2.0);
    double tilt = tiltDegrees == 0 ? 1 : std::cos(tiltDegrees * 3.14159265358979 / 180);
    cairo_scale(cr, scale, scale * tilt);
    cairo_translate(cr, -m_width / 2.0, -m_height / 2.0);
    cairo_set_source_surface(cr, layer, 0, 0);
    // At rest it's a plain copy, and scaled it's filtered.
    cairo_pattern_set_filter(cairo_get_source(cr), scale == 1 && tilt == 1 ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_BILINEAR);
    if (alpha >= 1)
        cairo_paint(cr);
    else
        cairo_paint_with_alpha(cr, alpha);
    cairo_restore(cr);
}

} // namespace BiscottiWeb
