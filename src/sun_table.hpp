// The game's own light table, found by what is in it and not by a fixed place. Seen in Light Recorder 5's recording (four times of day).
//   0 tint r g b, 3 factor   4 to the sun   8 to the moon   12, 16 to the light in use, twice   24, 25 angle of sun and moon from straight up, in degrees   29 lux
// The two angles have to agree with the two directions, the light has to come from the sun or the moon (the game holds a low sun a little higher), and there has
// to be light with a color. Tested on the real recording: exactly the two copies of the table in each of 12 views. Without the last rules zeros and ones pass too.
namespace sun_table {
constexpr int FLOATS = 32;
struct Table { float f[FLOATS]; };
inline bool unit(const float* v) { const float l = v[0] * v[0] + v[1] * v[1] + v[2] * v[2]; return l > .9995f && l < 1.0005f; }
inline bool angle(float deg, float z) { return deg > 0 && deg < 180 && std::abs(std::cos(deg * .01745329252f) - z) < 2e-4f; }
inline bool fits(const float* f) { // f has FLOATS numbers
    if (!angle(f[24], f[6]) || !angle(f[25], f[10])) return false;
    if (!unit(f + 4) || !unit(f + 8) || !unit(f + 12) || f[12] != f[16] || f[13] != f[17] || f[14] != f[18]) return false;
    for (int i = 0; i < 3; i++) if (!(f[i] > 1e-3f && f[i] <= 1.001f)) return false; if (!(f[3] >= 0 && f[3] <= 100) || !(f[29] > 1e-3f && f[29] < 1e6f)) return false;
    auto dot = [&](int a, int b) { return f[a] * f[b] + f[a + 1] * f[b + 1] + f[a + 2] * f[b + 2]; }; auto slanted = [&](int a) { int k = 0; for (int i = 0; i < 3; i++) k += std::abs(f[a + i]) > 1e-3f; return k > 1; };
    return (dot(12, 4) > .99f || dot(12, 8) > .99f) && dot(4, 8) < .9999f && slanted(4) && slanted(8) && slanted(12);
}
// Once the place is known: is this still the table? The numbers in it are not all renewed at the same moment, so while the sun moves the angles lag behind the directions, and the game holds a low sun
// much higher than it stands. The strict rules above are for finding it among everything else; here they only threw good readings away (4.1.8: 30 to 70 % of them). off: the game has no sun or moon on.
inline bool reads(const float* f, bool& off) {
    off = false; if (!unit(f + 4) || !unit(f + 8) || !unit(f + 12)) return false; for (int i = 0; i < 3; i++) if (!(f[i] >= 0 && f[i] <= 1.001f)) return false; if (!(f[3] >= 0 && f[3] <= 100) || !(f[29] >= 0 && f[29] < 1e6f)) return false;
    if (!(std::abs(std::cos(f[24] * .01745329252f) - f[6]) < .05f) || !(std::abs(std::cos(f[25] * .01745329252f) - f[10]) < .05f)) return false; off = f[3] == 0 || f[29] == 0 || f[0] + f[1] + f[2] == 0; if (off) return true;
    auto dot = [&](int a, int b) { return f[a] * f[b] + f[a + 1] * f[b + 1] + f[a + 2] * f[b + 2]; }; return dot(12, 4) > .9f || dot(12, 8) > .9f;
}
}
