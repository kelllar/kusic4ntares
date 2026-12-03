#include "ui/Orb.h"

namespace k4ui
{

Orb::Orb()
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setRepaintsOnMouseActivity (true);
    buildTextures();
}

void Orb::buildTextures()
{
    // ---- halo: a dense ring of dust with a soft inner and outer falloff ----
    {
        const int S = 1024;
        haloTexture = juce::Image (juce::Image::ARGB, S, S, true);
        juce::Graphics g (haloTexture);
        juce::Random rng (0x4d33);
        const float c = (float) S * 0.5f;

        for (int i = 0; i < 28000; ++i)
        {
            const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            const float band = 0.928f + rng.nextFloat() * 0.078f;
            const float rr = band * (float) S * 0.5f;
            const float x = c + std::cos (a) * rr;
            const float y = c + std::sin (a) * rr;
            const float s = 0.6f + rng.nextFloat() * 2.3f;
            const float alpha = 0.34f + rng.nextFloat() * 0.62f;
            const auto col = rng.nextFloat() < 0.85f
                ? juce::Colour (0xffffffff)
                : juce::Colour (0xffe8e4f2);
            g.setColour (col.withAlpha (alpha));
            g.fillEllipse (x - s * 0.5f, y - s * 0.5f, s, s);
        }

        // a few brighter sparks just outside the dense band
        for (int i = 0; i < 1400; ++i)
        {
            const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            const float rr = (0.970f + rng.nextFloat() * 0.065f) * (float) S * 0.5f;
            const float s = 1.0f + rng.nextFloat() * 3.2f;
            g.setColour (juce::Colours::white.withAlpha (0.30f + rng.nextFloat() * 0.60f));
            g.fillEllipse (c + std::cos (a) * rr - s * 0.5f,
                           c + std::sin (a) * rr - s * 0.5f, s, s);
        }
    }

    // ---- core: granular violet plasma ------------------------------------
    {
        const int S = 512;
        coreTexture = juce::Image (juce::Image::ARGB, S, S, true);
        juce::Graphics g (coreTexture);
        juce::Random rng (0x7a11);
        const float c = (float) S * 0.5f;

        for (int i = 0; i < 9000; ++i)
        {
            const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            const float rr = std::sqrt (rng.nextFloat()) * (float) S * 0.49f;
            const float x = c + std::cos (a) * rr;
            const float y = c + std::sin (a) * rr;
            const float s = 0.8f + rng.nextFloat() * 4.4f;
            const float alpha = 0.20f + rng.nextFloat() * 0.75f;
            const auto col = rng.nextFloat() < 0.46f
                ? juce::Colour (0xfff3ecff)
                : (rng.nextFloat() < 0.55f ? juce::Colour (0xffb08ad4)
                                           : juce::Colour (0xff6a478c));
            g.setColour (col.withAlpha (alpha));
            g.fillEllipse (x - s * 0.5f, y - s * 0.5f, s, s);
        }
    }
}

juce::Path Orb::makeBlob (juce::Point<float> centre, float radius) const
{
    juce::Path p;
    const int steps = 120;

    for (int i = 0; i < steps; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / (float) steps;
        const float warp = 1.0f
            + 0.070f * std::sin (3.0f * a + phase * 1.35f)
            + 0.040f * std::sin (5.0f * a - phase * 1.90f + 0.7f)
            + 0.022f * std::sin (8.0f * a + phase * 0.95f);

        const float rr = radius * warp * (1.0f + 0.03f * energy);
        const juce::Point<float> q (centre.x + std::sin (a) * rr,
                                    centre.y - std::cos (a) * rr);
        if (i == 0) p.startNewSubPath (q);
        else        p.lineTo (q);
    }

    p.closeSubPath();
    return p;
}

void Orb::tick (float newEnergy)
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    double dt = lastTickMs > 0.0 ? (now - lastTickMs) / 1000.0 : 1.0 / 30.0;
    lastTickMs = now;
    dt = juce::jlimit (0.005, 0.080, dt);

    energy += (juce::jlimit (0.0f, 1.0f, newEnergy) - energy) * 0.10f;
    phase += (float) dt * (1.05f + 1.10f * energy);
    repaint();
}

void Orb::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    if (R < 20.0f) return;

    const float e = juce::jlimit (0.0f, 1.0f, energy);

    // ---- outer glow ------------------------------------------------------
    {
        juce::ColourGradient glow (juce::Colours::transparentBlack, c.x, c.y,
                                   juce::Colours::transparentBlack, c.x + R * 1.08f, c.y, true);
        glow.addColour (0.68, juce::Colour (0xff8f8d9a).withAlpha (0.030f));
        glow.addColour (0.88, juce::Colour (0xffb0adb8).withAlpha (0.105f + 0.05f * e));
        glow.addColour (0.96, juce::Colour (0xffd8d5e2).withAlpha (0.055f));
        glow.addColour (1.00, juce::Colours::transparentBlack);
        g.setGradientFill (glow);
        g.fillEllipse (juce::Rectangle<float> (R * 1.92f, R * 1.92f).withCentre (c));
    }

    // ---- soft band behind the dust --------------------------------------
    {
        juce::ColourGradient band (juce::Colours::transparentBlack, c.x, c.y,
                                   juce::Colours::transparentBlack, c.x + R, c.y, true);
        band.addColour (0.88, juce::Colours::transparentBlack);
        band.addColour (0.945, juce::Colour (0xfff6f4fb).withAlpha (0.08f));
        band.addColour (0.978, juce::Colour (0xffffffff).withAlpha (0.18f + 0.04f * e));
        band.addColour (1.015, juce::Colours::transparentBlack);
        g.setGradientFill (band);
        g.fillEllipse (juce::Rectangle<float> (R * 1.92f, R * 1.92f).withCentre (c));
    }

    // ---- particle halo (two counter-rotating cached copies) --------------
    {
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::rotation (phase * 0.045f, c.x, c.y));
        g.setOpacity (0.82f + 0.05f * e);
        g.drawImage (haloTexture,
                     juce::Rectangle<float> (R * 1.96f, R * 1.96f).withCentre (c),
                     juce::RectanglePlacement::stretchToFit);

        g.addTransform (juce::AffineTransform::rotation (-phase * 0.085f, c.x, c.y));
        g.setOpacity (0.14f);
        g.drawImage (haloTexture,
                     juce::Rectangle<float> (R * 1.92f, R * 1.92f).withCentre (c),
                     juce::RectanglePlacement::stretchToFit);
    }

    // ---- violet ring -----------------------------------------------------
    {
        const float ringR = R * 0.415f;
        auto ring = juce::Rectangle<float> (ringR * 2.0f, ringR * 2.0f).withCentre (c);

        g.setColour (colour::orbRing.withAlpha (0.05f));
        g.drawEllipse (ring, R * 0.075f);
        g.setColour (colour::orbRing.withAlpha (0.12f));
        g.drawEllipse (ring, R * 0.032f);
        g.setColour (colour::orbRing.withAlpha (0.92f));
        g.drawEllipse (ring, juce::jmax (1.4f, R * 0.016f));

        // slowly travelling highlight on the ring
        const float a0 = phase * 0.65f;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, a0, a0 + 1.15f, true);
        g.setColour (juce::Colours::white.withAlpha (0.42f));
        g.strokePath (arc, juce::PathStrokeType (juce::jmax (1.4f, R * 0.017f),
                                                 juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    // ---- fluid core ------------------------------------------------------
    {
        const float coreR = R * (0.268f + 0.010f * e);

        // soft purple aura behind the blob
        {
            juce::ColourGradient glow (juce::Colour (0xff563d70).withAlpha (0.20f), c.x, c.y,
                                       juce::Colours::transparentBlack,
                                       c.x + coreR * 1.35f, c.y, true);
            g.setGradientFill (glow);
            g.fillEllipse (juce::Rectangle<float> (coreR * 2.7f, coreR * 2.7f).withCentre (c));
        }

        auto blob = makeBlob (c, coreR);

        juce::ColourGradient body (juce::Colour (0xffab88cc), c.x, c.y - coreR * 0.55f,
                                   juce::Colour (0xff2a1838), c.x, c.y + coreR, false);
        g.setGradientFill (body);
        g.fillPath (blob);

        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (blob);
            juce::ColourGradient shine (juce::Colours::white.withAlpha (0.16f),
                                        c.x - coreR * 0.25f, c.y - coreR * 0.35f,
                                        juce::Colours::transparentBlack,
                                        c.x + coreR * 0.55f, c.y + coreR * 0.55f, true);
            g.setGradientFill (shine);
            g.fillPath (blob);
        }

        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (blob);
            g.setOpacity (1.0f);

            juce::Graphics::ScopedSaveState saveImage (g);
            g.addTransform (juce::AffineTransform::rotation (phase * 0.34f, c.x, c.y));
            g.drawImage (coreTexture,
                         juce::Rectangle<float> (coreR * 2.1f, coreR * 2.1f).withCentre (c),
                         juce::RectanglePlacement::stretchToFit);

            juce::Graphics::ScopedSaveState saveImage2 (g);
            g.addTransform (juce::AffineTransform::rotation (-phase * 0.21f, c.x, c.y));
            g.setOpacity (0.26f);
            g.drawImage (coreTexture,
                         juce::Rectangle<float> (coreR * 2.3f, coreR * 2.3f).withCentre (c),
                         juce::RectanglePlacement::stretchToFit);
            g.setOpacity (1.0f);

            // rotating diagonal sheen
            const float ca = std::cos (phase * 0.55f);
            const float sa = std::sin (phase * 0.55f);
            const juce::Point<float> p1 (c.x - ca * coreR, c.y - sa * coreR);
            const juce::Point<float> p2 (c.x + ca * coreR, c.y + sa * coreR);
            juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.10f), p1.x, p1.y,
                                        juce::Colours::transparentBlack, p2.x, p2.y, false);
            g.setGradientFill (sheen);
            g.fillPath (blob);

            // a slow rotating spiral arm, clipped to the blob
            {
                juce::Graphics::ScopedSaveState swirlSave (g);
                g.addTransform (juce::AffineTransform::rotation (phase * 0.42f, c.x, c.y));
                juce::Path arm;
                arm.startNewSubPath (c.x - coreR * 0.72f, c.y - coreR * 0.10f);
                arm.cubicTo (c.x - coreR * 0.25f, c.y - coreR * 0.62f,
                             c.x + coreR * 0.30f, c.y + coreR * 0.50f,
                             c.x + coreR * 0.72f, c.y + coreR * 0.05f);
                g.setColour (juce::Colours::white.withAlpha (0.10f));
                g.strokePath (arm, juce::PathStrokeType (coreR * 0.30f,
                                                         juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
                g.setColour (juce::Colour (0xffd9c8ef).withAlpha (0.12f));
                g.strokePath (arm, juce::PathStrokeType (coreR * 0.10f,
                                                         juce::PathStrokeType::curved,
                                                         juce::PathStrokeType::rounded));
            }
        }

        g.setColour (juce::Colour (0xffd9c8ef).withAlpha (0.45f));
        g.strokePath (blob, juce::PathStrokeType (juce::jmax (1.0f, R * 0.008f)));

        // upper-left rim catch light
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (juce::Rectangle<int> (juce::roundToInt (c.x - coreR),
                                                       juce::roundToInt (c.y - coreR),
                                                       juce::roundToInt (coreR * 1.25f),
                                                       juce::roundToInt (coreR * 1.25f)));
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.strokePath (blob, juce::PathStrokeType (juce::jmax (1.2f, R * 0.007f)));
        }
    }
}

void Orb::mouseDown (const juce::MouseEvent& e)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float R = juce::jmin ((float) getWidth(), (float) getHeight()) * 0.5f;
    const float d = c.getDistanceFrom (e.position);

    draggingSpeed = d < R * 0.46f;
    draggingAmount = ! draggingSpeed;
    dragStartY = e.position.y;
    startSpeed = speed01;
    startAmount = amount01;
}

void Orb::mouseDrag (const juce::MouseEvent& e)
{
    const float R = juce::jmin ((float) getWidth(), (float) getHeight()) * 0.5f;
    const float dy = (dragStartY - e.position.y) / juce::jmax (1.0f, R * 0.9f);

    if (draggingSpeed)
    {
        const float v = juce::jlimit (0.0f, 1.0f, startSpeed + dy);
        if (std::abs (v - speed01) > 0.0005f)
        {
            speed01 = v;
            repaint();
            if (onSpeedChanged) onSpeedChanged (speed01);
        }
    }
    else if (draggingAmount)
    {
        const float v = juce::jlimit (0.0f, 1.0f, startAmount + dy);
        if (std::abs (v - amount01) > 0.0005f)
        {
            amount01 = v;
            repaint();
            if (onAmountChanged) onAmountChanged (amount01);
        }
    }
}

void Orb::mouseUp (const juce::MouseEvent&)
{
    draggingSpeed = draggingAmount = false;
}

} // namespace k4ui
