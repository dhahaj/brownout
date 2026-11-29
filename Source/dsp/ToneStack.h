#pragma once

// The passive Treble / Middle / Bass tone stack found in most valve guitar amps.
//
// Every knob moves poles and zeros at once, the knobs interact and the stack loses a lot of
// level, just like the real circuit. The transfer function is the exact
// third-order one derived by D. Yeh and J. O. Smith ("Discretization of the '59 Fender Bassman
// tone stack", DAFx 2006), checked here against a nodal analysis of the circuit. It is
// discretised with the bilinear transform and run as a transposed direct form II in doubles.
//
//   in --+-- C1 ------------------ treble pot (R1) top
//        |                                |  (wiper = out)
//        |                         treble pot bottom
//        |                                |
//        +-- R4 --+-- C2 -----------------+
//                 |                       |
//                 |                bass pot (R2, variable)
//                 |                       |
//                 |                 mid pot (R3) top
//                 |                       |
//                 +-- C3 ---------- mid pot wiper
//                                         |
//                                 mid pot bottom = ground

#include "DspUtil.h"
#include <complex>

namespace brn
{
struct ToneStackParts
{
    double r1, r2, r3, r4;   // treble pot, bass pot, mid pot, slope resistor (ohms)
    double c1, c2, c3;       // treble cap, bass cap, mid cap (farads)
};

struct ToneStackAnalog
{
    double b1 = 0, b2 = 0, b3 = 0;       // numerator (b0 = 0)
    double a0 = 1, a1 = 0, a2 = 0, a3 = 0;

    /** t, m, l: treble, middle and bass pot positions as resistance fractions 0..1. */
    static ToneStackAnalog make (const ToneStackParts& p, double t, double m, double l) noexcept
    {
        const double R1 = p.r1, R2 = p.r2, R3 = p.r3, R4 = p.r4, C1 = p.c1, C2 = p.c2, C3 = p.c3;
        ToneStackAnalog h;
        h.b1 = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);
        h.b2 = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
             + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
             + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);
        const double C123 = C1 * C2 * C3;
        h.b3 = l * m * C123 * (R1 * R2 * R3 + R2 * R3 * R4) - m * m * C123 * (R1 * R3 * R3 + R3 * R3 * R4)
             + m * C123 * (R1 * R3 * R3 + R3 * R3 * R4) + t * C123 * R1 * R3 * R4 - t * m * C123 * R1 * R3 * R4
             + t * l * C123 * R1 * R2 * R4;
        h.a0 = 1.0;
        h.a1 = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);
        h.a2 = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
             + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
             + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4 + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);
        h.a3 = l * m * C123 * (R1 * R2 * R3 + R2 * R3 * R4) - m * m * C123 * (R1 * R3 * R3 + R3 * R3 * R4)
             + m * C123 * (R3 * R3 * R4 + R1 * R3 * R3 - R1 * R3 * R4) + l * C123 * R1 * R2 * R4 + C123 * R1 * R3 * R4;
        return h;
    }

    double magnitude (double hz) const noexcept
    {
        const std::complex<double> s (0.0, twoPi * hz);
        const auto num = s * (b1 + s * (b2 + s * b3));
        const auto den = a0 + s * (a1 + s * (a2 + s * a3));
        return std::abs (num / den);
    }
};

class ToneStack
{
public:
    void prepare (double fs) noexcept
    {
        c = 2.0 * fs;
        reset();
    }

    void reset() noexcept { z1 = z2 = z3 = 0.0; }

    void set (const ToneStackParts& p, double t, double m, double l) noexcept
    {
        const auto h = ToneStackAnalog::make (p, t, m, l);
        const double c2 = c * c, c3 = c2 * c;
        const double B1 = h.b1 * c, B2 = h.b2 * c2, B3 = h.b3 * c3;
        const double A1 = h.a1 * c, A2 = h.a2 * c2, A3 = h.a3 * c3;
        const double inv = 1.0 / (h.a0 + A1 + A2 + A3);
        b0 = (B1 + B2 + B3) * inv;
        b1 = (B1 - B2 - 3.0 * B3) * inv;
        b2 = (-B1 - B2 + 3.0 * B3) * inv;
        b3 = (-B1 + B2 - B3) * inv;
        a1 = (3.0 * h.a0 + A1 - A2 - 3.0 * A3) * inv;
        a2 = (3.0 * h.a0 - A1 - A2 + 3.0 * A3) * inv;
        a3 = (h.a0 - A1 + A2 - A3) * inv;
    }

    double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y + z3;
        z3 = b3 * x - a3 * y;
        return y;
    }

private:
    double c = 384000.0;
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, a1 = 0, a2 = 0, a3 = 0;
    double z1 = 0, z2 = 0, z3 = 0;
};
} // namespace brn
