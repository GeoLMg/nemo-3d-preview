#include "mesh.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <png.h>
#include <stdexcept>
#include <sys/resource.h>
#include <unistd.h>

using Pixel = std::array<unsigned char, 4>;
using XY = glm::dvec2;
double edge(XY a, XY b) { return a.x * b.y - a.y * b.x; }
std::vector<Pixel> render(std::vector<T> faces, int size) {
  // Orthographic camera, Z up. Fit the projected silhouette, including thin
  // parts.
  V eye = glm::normalize(V(4, -6, 4)),
    right = glm::normalize(glm::cross(V(0, 0, 1), eye)),
    up = glm::cross(eye, right);
  XY lo(10), hi(-10);
  for (auto &t : faces)
    for (auto &p : t) {
      p = {glm::dot(p, right), -glm::dot(p, up), glm::dot(p, eye)};
      lo = glm::min(lo, XY(p));
      hi = glm::max(hi, XY(p));
    }
  int ss = size <= 256 ? 3 : 2, w = size * ss;
  double scale = .9 * w / std::max(hi.x - lo.x, hi.y - lo.y);
  if (!std::isfinite(scale))
    throw std::runtime_error("Empty projection");
  auto screen = [&](V p) { return (XY(p) - (lo + hi) * .5) * scale + w * .5; };
  std::vector<double> depth(w * w, -10);
  std::vector<Pixel> color(w * w);
  bool visible = false;
  for (auto &t : faces) {
    XY a = screen(t[0]), b = screen(t[1]), c = screen(t[2]);
    double area = edge(b - a, c - a);
    if (std::abs(area) < 1e-12)
      continue;
    V n = glm::normalize(glm::cross(t[1] - t[0], t[2] - t[0]));
    if (n.z < 0)
      n = -n;
    double key = std::max(0., glm::dot(n, glm::normalize(V(-.5, -.75, .6))));
    double fill = std::max(0., glm::dot(n, glm::normalize(V(.9, .1, .3))));
    double light = .33 + .62 * key + .27 * fill;
    Pixel shade{(unsigned char)(35 + 70 * light),
                (unsigned char)(40 + 145 * light),
                (unsigned char)(60 + 165 * light), 255};
    XY start = glm::min(a, glm::min(b, c)), end = glm::max(a, glm::max(b, c));
    for (int y = int(start.y); y <= int(end.y); y++)
      for (int x = int(start.x); x <= int(end.x); x++) {
        XY p = XY(x + .5, y + .5) - a;
        double u = edge(p, c - a) / area, v = edge(b - a, p) / area;
        if (u < 0 || v < 0 || u + v > 1)
          continue;
        double z = (1 - u - v) * t[0].z + u * t[1].z + v * t[2].z;
        int i = y * w + x;
        if (z > depth[i]) {
          depth[i] = z;
          color[i] = shade;
          visible = true;
        }
      }
  }
  if (!visible)
    throw std::runtime_error("No visible triangles");
  std::vector<Pixel> out(size * size);
  for (int y = 0; y < size; y++)
    for (int x = 0; x < size; x++) {
      int count = 0, sum[3] = {};
      for (int j = 0; j < ss; j++)
        for (int i = 0; i < ss; i++) {
          auto p = color[(y * ss + j) * w + x * ss + i];
          if (p[3]) {
            count++;
            for (int k = 0; k < 3; k++)
              sum[k] += p[k];
          }
        }
      if (count) {
        auto &p = out[y * size + x];
        for (int k = 0; k < 3; k++)
          p[k] = sum[k] / count;
        p[3] = 255 * count / (ss * ss);
      }
    }
  return out;
}
// Area averaging in premultiplied alpha keeps a transparent border clean.
std::vector<Pixel> thumbnail(const std::string &path, int size) {
  std::string bytes;
  try {
    bytes = embedded_preview(path);
  } catch (const std::runtime_error &) {
    return {};
  }
  if (bytes.empty())
    return {};
  png_image im{};
  im.version = PNG_IMAGE_VERSION;
  if (!png_image_begin_read_from_memory(&im, bytes.data(), bytes.size()))
    return {};
  if (im.width > 4096 || im.height > 4096) {
    png_image_free(&im);
    return {};
  }
  im.format = PNG_FORMAT_RGBA;
  int w = im.width, h = im.height;
  std::vector<Pixel> src(w * h), out(size * size);
  if (!png_image_finish_read(&im, nullptr, src.data(), 0, nullptr))
    return {};
  int W = std::max(1, w * size / std::max(w, h)),
      H = std::max(1, h * size / std::max(w, h));
  bool visible = false;
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      int count = 0;
      uint64_t alpha = 0;
      uint64_t sum[3] = {};
      for (int j = y * h / H; j < std::max(y * h / H + 1, (y + 1) * h / H); j++)
        for (int i = x * w / W; i < std::max(x * w / W + 1, (x + 1) * w / W);
             i++) {
          auto p = src[j * w + i];
          count++;
          alpha += p[3];
          for (int k = 0; k < 3; k++)
            sum[k] += p[k] * p[3];
        }
      if (alpha) {
        auto &p = out[(y + (size - H) / 2) * size + x + (size - W) / 2];
        for (int k = 0; k < 3; k++)
          p[k] = sum[k] / alpha;
        p[3] = alpha / count;
        visible |= p[3] != 0;
      }
    }
  if (!visible)
    return {};
  return out;
}
int main(int argc, char **argv) {
  if (argc != 4) {
    fprintf(stderr, "Usage: nemo-3d-thumbnailer SIZE INPUT OUTPUT\n");
    return 2;
  }
  alarm(20);
  rlimit mem{768UL << 20, 768UL << 20}, cpu{12, 13};
  if (setrlimit(RLIMIT_AS, &mem) || setrlimit(RLIMIT_CPU, &cpu))
    return 1;
  try {
    int size = 0;
    std::string s(argv[1]);
    auto r = std::from_chars(s.data(), s.data() + s.size(), size);
    if (r.ec != std::errc{} || r.ptr != s.data() + s.size() || size < 1 ||
        size > 1024)
      throw std::runtime_error("Invalid size");
    auto pixels = thumbnail(argv[2], size);
    if (pixels.empty())
      pixels = render(load(argv[2]), size);
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    image.width = image.height = size;
    image.format = PNG_FORMAT_RGBA;
    if (!png_image_write_to_file(&image, argv[3], 0, pixels.data(), 0, nullptr))
      throw std::runtime_error(image.message);
  } catch (const std::exception &e) {
    fprintf(stderr, "nemo-3d: %s\n", e.what());
    return 1;
  }
}
