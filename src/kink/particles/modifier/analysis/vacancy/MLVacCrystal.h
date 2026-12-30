// Native implementation of Site Balance Analysis (SBA), formerly ML-VAC v4 (ML-VAC afafe0a9, detector_v4.py).
// Coordinates are relative to the box origin. Only the adapter uses Kink's data objects.
#pragma once
#include <array>
#include <cmath>
#include <compare>
#include <string>
#include <vector>

namespace Kink::MLVac {

struct V {
    double v[3]{};
    double& operator[](int i) { return v[i]; }
    double operator[](int i) const { return v[i]; }
    auto operator<=>(const V&) const = default;
    V operator-() const { return {-v[0], -v[1], -v[2]}; }
    V operator+(V b) const { return {v[0] + b[0], v[1] + b[1], v[2] + b[2]}; }
    V operator-(V b) const { return *this + -b; }
    V operator*(double s) const { return {v[0] * s, v[1] * s, v[2] * s}; }
    V operator*(V b) const { return {v[0] * b[0], v[1] * b[1], v[2] * b[2]}; }
    V operator/(V b) const { return {v[0] / b[0], v[1] / b[1], v[2] / b[2]}; }
    V& operator+=(V b) { return *this = *this + b; }
    V round() const { return {std::nearbyint(v[0]), std::nearbyint(v[1]), std::nearbyint(v[2])}; }
    double dot(V b) const { return v[0] * b[0] + v[1] * b[1] + v[2] * b[2]; }
    V cross(V b) const { return {v[1] * b[2] - v[2] * b[1], v[2] * b[0] - v[0] * b[2], v[0] * b[1] - v[1] * b[0]}; }
    double norm2() const { return dot(*this); }
    double norm() const { return std::sqrt(norm2()); }
    V delta(V box) const { return *this - (*this / box).round() * box; }
    V wrap(V box) const
    {
        V a;
        for(int k = 0; k < 3; ++k) {
            a[k] = std::fmod(v[k], box[k]);
            if(a[k] < 0) a[k] += box[k];
            if(a[k] >= box[k]) a[k] = 0;
        }
        return a;
    }
};
using Points = std::vector<V>;
struct Marker {
    V position;
    int role, degree, site;
};
struct Link {
    int a, b, type;
};
struct Result {
    V scale{};
    int sites = 0, extra = 0, dropped = 0, recombined = 0, focus = 0;
    bool certain = false;
    Points vacancies;
    std::vector<int> contested;
    std::vector<std::string> warnings;
    std::vector<Marker> nodes;
    std::vector<Link> links;
};

using Check = void (*)();
Result analyse(Points x, V box, double a0, bool bcc, int layers, int focus, Check check);
Points fitVoids(const Points& x, V box, Points centers, double a0, bool bcc, Check check);
int matches(const Points& a, const Points& b, V box, Check check);

}  // namespace Kink::MLVac
