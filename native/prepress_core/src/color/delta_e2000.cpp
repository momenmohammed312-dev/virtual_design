#include "color/delta_e2000.h"

#include <algorithm>
#include <cmath>

namespace pp {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwentyFivePowSeven = 6103515625.0;  // 25^7

[[nodiscard]] double deg_to_rad(double degrees) noexcept {
    return degrees * kPi / 180.0;
}

[[nodiscard]] double rad_to_deg(double radians) noexcept {
    return radians * 180.0 / kPi;
}

[[nodiscard]] double hue_degrees(double a, double b) noexcept {
    if (a == 0.0 && b == 0.0) {
        return 0.0;
    }
    double hue = rad_to_deg(std::atan2(b, a));
    if (hue < 0.0) {
        hue += 360.0;
    }
    return hue;
}

[[nodiscard]] double pow_seven(double value) noexcept {
    const double squared = value * value;
    const double cubed = squared * value;
    return cubed * cubed * value;
}

}  // namespace

double delta_e2000(const LabColor& first, const LabColor& second) noexcept {
    const double c1 = std::hypot(first.a, first.b);
    const double c2 = std::hypot(second.a, second.b);
    const double c_bar = (c1 + c2) / 2.0;

    const double c_bar_seven = pow_seven(c_bar);
    const double g = 0.5 * (1.0 - std::sqrt(
                                      c_bar_seven /
                                      (c_bar_seven + kTwentyFivePowSeven)));

    const double a1_prime = (1.0 + g) * first.a;
    const double a2_prime = (1.0 + g) * second.a;

    const double c1_prime = std::hypot(a1_prime, first.b);
    const double c2_prime = std::hypot(a2_prime, second.b);

    const double h1_prime = hue_degrees(a1_prime, first.b);
    const double h2_prime = hue_degrees(a2_prime, second.b);

    const double delta_l_prime = second.l - first.l;
    const double delta_c_prime = c2_prime - c1_prime;

    double delta_h_prime = 0.0;
    if (c1_prime * c2_prime != 0.0) {
        const double hue_difference = h2_prime - h1_prime;
        if (std::abs(hue_difference) <= 180.0) {
            delta_h_prime = hue_difference;
        } else if (hue_difference > 180.0) {
            delta_h_prime = hue_difference - 360.0;
        } else {
            delta_h_prime = hue_difference + 360.0;
        }
    }
    const double delta_big_h_prime =
        2.0 * std::sqrt(c1_prime * c2_prime) *
        std::sin(deg_to_rad(delta_h_prime) / 2.0);

    const double l_bar_prime = (first.l + second.l) / 2.0;
    const double c_bar_prime = (c1_prime + c2_prime) / 2.0;

    double h_bar_prime = 0.0;
    if (c1_prime * c2_prime == 0.0) {
        h_bar_prime = h1_prime + h2_prime;
    } else if (std::abs(h1_prime - h2_prime) <= 180.0) {
        h_bar_prime = (h1_prime + h2_prime) / 2.0;
    } else if (h1_prime + h2_prime < 360.0) {
        h_bar_prime = (h1_prime + h2_prime + 360.0) / 2.0;
    } else {
        h_bar_prime = (h1_prime + h2_prime - 360.0) / 2.0;
    }

    const double t = 1.0 -
                     0.17 * std::cos(deg_to_rad(h_bar_prime - 30.0)) +
                     0.24 * std::cos(deg_to_rad(2.0 * h_bar_prime)) +
                     0.32 * std::cos(deg_to_rad(3.0 * h_bar_prime + 6.0)) -
                     0.20 * std::cos(deg_to_rad(4.0 * h_bar_prime - 63.0));

    const double delta_theta =
        30.0 * std::exp(-std::pow((h_bar_prime - 275.0) / 25.0, 2.0));

    const double c_bar_prime_seven = pow_seven(c_bar_prime);
    const double rc = 2.0 * std::sqrt(c_bar_prime_seven /
                                      (c_bar_prime_seven + kTwentyFivePowSeven));

    const double l_offset = l_bar_prime - 50.0;
    const double sl =
        1.0 + (0.015 * l_offset * l_offset) /
                  std::sqrt(20.0 + l_offset * l_offset);
    const double sc = 1.0 + 0.045 * c_bar_prime;
    const double sh = 1.0 + 0.015 * c_bar_prime * t;

    const double rt = -std::sin(deg_to_rad(2.0 * delta_theta)) * rc;

    const double term_l = delta_l_prime / sl;
    const double term_c = delta_c_prime / sc;
    const double term_h = delta_big_h_prime / sh;

    return std::sqrt(term_l * term_l + term_c * term_c + term_h * term_h +
                     rt * term_c * term_h);
}

}  // namespace pp
