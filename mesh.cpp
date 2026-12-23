#include "mesh.hpp"
#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <charconv>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <libxml/parser.h>
#include <map>
#include <memory>
#include <sstream>
#include <sys/stat.h>
namespace {
constexpr size_t limit = 1500000;
void check(bool ok) {
  if (!ok)
    throw std::runtime_error("Invalid geometry or resource limit");
}
template <class X> X read(std::istream &s) {
  X x;
  check(bool(s >> x));
  return x;
}
V point(std::istream &s) {
  return {read<double>(s), read<double>(s), read<double>(s)};
}
int integer(std::string_view s) {
  int i;
  auto r = std::from_chars(s.data(), s.data() + s.size(), i);
  check(r.ec == std::errc{} && r.ptr == s.data() + s.size());
  return i;
}
using Faces = std::vector<T>;
void add(Faces &f, V a, V b, V c) {
  check(f.size() < limit);
  f.push_back({a, b, c});
}
void stl(std::ifstream &s, size_t size, Faces &f) {
  if (size >= 84) {
    s.seekg(80);
    uint32_t count;
    s.read((char *)&count, 4);
    if (84 + 50ULL * count == size) {
      for (unsigned i = 0; i < count; i++) {
        float d[12];
        check(bool(s.read((char *)d, 48).ignore(2)));
        add(f, V(d[3], d[4], d[5]), V(d[6], d[7], d[8]), V(d[9], d[10], d[11]));
      }
      return;
    }
    s.seekg(0);
  }
  auto expect = [&](const char *w) { check(read<std::string>(s) == w); };
  std::string w, line;
  bool solid = false;
  while (s >> w) {
    if (w == "solid" || w == "endsolid") {
      check(solid == (w == "endsolid"));
      solid = !solid;
      getline(s, line);
      continue;
    }
    check(solid && w == "facet");
    expect("normal");
    point(s);
    expect("outer");
    expect("loop");
    T t;
    for (auto &p : t) {
      expect("vertex");
      p = point(s);
    }
    expect("endloop");
    expect("endfacet");
    add(f, t[0], t[1], t[2]);
  }
  check(!solid);
}
void obj(std::istream &s, Faces &f) {
  std::vector<V> v;
  std::string line, k;
  while (getline(s, line)) {
    std::istringstream row(line);
    if (!(row >> k))
      continue;
    if (k == "v") {
      check(v.size() < limit * 3);
      v.push_back(point(row));
    }
    if (k == "f") {
      std::vector<V> a;
      while (row >> k && k[0] != '#') {
        int i = integer(k.substr(0, k.find('/')));
        check(i != 0 && a.size() < 100000);
        a.push_back(v.at(i < 0 ? v.size() + i : i - 1));
      }
      check(a.size() >= 3);
      for (size_t i = 2; i < a.size(); i++)
        add(f, a[0], a[i - 1], a[i]);
    }
  }
}
using Mat = glm::dmat4;
using Key = std::pair<std::string, int>;
struct Ref {
  Key id;
  Mat m{1};
};
struct Object {
  Faces faces;
  std::vector<Ref> parts;
};
bool tag(xmlNode *n, const char *s) {
  return n && n->type == XML_ELEMENT_NODE && xmlStrEqual(n->name, BAD_CAST s);
}
std::string attr(xmlNode *n, const char *k, std::string def = "") {
  auto p = xmlGetProp(n, BAD_CAST k);
  if (!p)
    return def;
  std::string r((char *)p);
  xmlFree(p);
  return r;
}
double number(std::string s) {
  std::istringstream in(s);
  auto d = read<double>(in);
  check(in.peek() == EOF);
  return d;
}
std::string normalize(std::string path) {
  for (char &c : path)
    c = tolower((unsigned char)c);
  return (std::filesystem::path("/") / path).lexically_normal().string();
}
Ref ref(xmlNode *n, const std::string &part) {
  auto path = attr(n, "path");
  auto file =
      path.empty()
          ? part
          : normalize(
                (std::filesystem::path(part).parent_path() / path).string());
  Ref r{{file, integer(attr(n, "objectid"))}};
  if (xmlHasProp(n, BAD_CAST "transform")) {
    std::istringstream s(attr(n, "transform"));
    for (int i = 0; i < 4; i++)
      for (int j = 0; j < 3; j++)
        r.m[i][j] = read<double>(s);
  }
  return r;
}
auto parse(const std::string &data) {
  check(!data.empty() && data.find("<!DOCTYPE") == std::string::npos);
  std::unique_ptr<xmlDoc, decltype(&xmlFreeDoc)> doc(
      xmlReadMemory(data.data(), data.size(), nullptr, "UTF-8",
                    XML_PARSE_NONET | XML_PARSE_NOBLANKS |
#if LIBXML_VERSION >= 21300
                    XML_PARSE_NO_XXE |
#endif
                        XML_PARSE_NOERROR | XML_PARSE_NOWARNING),
      xmlFreeDoc);
  check(doc && !doc->intSubset);

  return doc;
}
void mf(const std::string &path, Faces &f) {
  std::unique_ptr<archive, decltype(&archive_read_free)> a(archive_read_new(),
                                                           archive_read_free);
  archive_read_support_format_zip(a.get());
  check(archive_read_open_filename(a.get(), path.c_str(), 65536) == ARCHIVE_OK);
  archive_entry *e;
  std::map<std::string, std::string> files;
  size_t total = 0;
  int entries = 0;
  while (archive_read_next_header(a.get(), &e) == ARCHIVE_OK) {
    check(++entries < 10000);
    auto name = archive_entry_pathname(e);
    if (!name)
      continue;
    auto file = normalize(name);
    if (file != "/_rels/.rels" &&
        std::filesystem::path(file).extension() != ".model")
      continue;
    check(!files.count(file));
    auto &data = files[file];
    char buf[65536];
    for (;;) {
      auto n = archive_read_data(a.get(), buf, sizeof buf);
      check(n >= 0 && (total += n) <= 128 * 1024 * 1024);
      if (!n)
        break;
      data.append(buf, n);
    }
  }
  std::string start = "/3d/3dmodel.model";
  if (files.count("/_rels/.rels")) {
    auto rel = parse(files.at("/_rels/.rels"));
    auto root = xmlDocGetRootElement(rel.get());
    check(root);
    for (auto n = root->children; n; n = n->next)
      if (tag(n, "Relationship") &&
          attr(n, "Type").find("/3dmodel") != std::string::npos) {
        start = normalize(attr(n, "Target"));
        break;
      }
  }
  std::map<Key, Object> objects;
  std::vector<Ref> build;
  for (auto &[part, data] : files) {
    if (part == "/_rels/.rels")
      continue;
    auto doc = parse(data);
    data.clear();
    auto root = xmlDocGetRootElement(doc.get());
    check(tag(root, "model"));
    // The final fit is unit independent. Component parts use the same units.
    for (auto section = root->children; section; section = section->next)
      for (auto n = section->children; n; n = n->next) {
        if (part == start && tag(section, "build") && tag(n, "item"))
          build.push_back(ref(n, part));
        if (!tag(section, "resources") || !tag(n, "object"))
          continue;
        int id = integer(attr(n, "id"));
        check(id > 0 && !objects.count({part, id}));
        auto &o = objects[{part, id}];
        std::vector<V> v;
        for (auto m = n->children; m; m = m->next)
          for (auto g = m->children; g; g = g->next) {
            if (tag(m, "components") && tag(g, "component"))
              o.parts.push_back(ref(g, part));
            if (!tag(m, "mesh"))
              continue;
            for (auto p = g->children; p; p = p->next) {
              if (tag(g, "vertices") && tag(p, "vertex"))
                v.emplace_back(number(attr(p, "x")), number(attr(p, "y")),
                               number(attr(p, "z")));
              if (tag(g, "triangles") && tag(p, "triangle")) {
                auto get = [&](const char *k) {
                  return v.at(integer(attr(p, k)));
                };
                add(o.faces, get("v1"), get("v2"), get("v3"));
              }
            }
          }
      }
  }
  size_t visits = 0;
  std::function<void(Ref, Mat, int)> emit = [&](Ref r, Mat parent, int depth) {
    check(depth < 64 && ++visits < 100000);
    auto &o = objects.at(r.id);
    Mat m = parent * r.m;
    check(!o.faces.empty() || !o.parts.empty());
    for (auto t : o.faces) {
      for (auto &p : t)
        p = V(m * glm::dvec4(p, 1));
      add(f, t[0], t[1], t[2]);
    }
    for (auto c : o.parts)
      emit(c, m, depth + 1);
  };
  for (auto r : build)
    emit(r, Mat(1), 0);
}
} // namespace
std::vector<T> load(const std::string &path) {
  struct stat sb;
  check(!stat(path.c_str(), &sb) && S_ISREG(sb.st_mode) && sb.st_size > 0 &&
        sb.st_size <= 256 * 1024 * 1024);
  std::ifstream s(path, std::ios::binary);
  check(bool(s));
  Faces f;
  auto ext = path.substr(path.find_last_of('.') + 1);
  for (char &c : ext)
    c = tolower((unsigned char)c);
  if (ext == "3mf" || (ext != "stl" && ext != "obj" && s.peek() == 'P'))
    mf(path, f);
  else if (ext == "obj")
    obj(s, f);
  else if (ext == "stl")
    stl(s, sb.st_size, f);
  else {
    try {
      stl(s, sb.st_size, f);
    } catch (const std::runtime_error &) {
      f.clear();
      s.clear();
      s.seekg(0);
      obj(s, f);
    }
  }
  check(!f.empty());
  V lo(1e30), hi(-1e30);
  for (auto &t : f)
    for (auto p : t) {
      for (int i = 0; i < 3; i++)
        check(std::abs(p[i]) < 1e25);
      lo = glm::min(lo, p);
      hi = glm::max(hi, p);
    }
  V center = (lo + hi) * .5;
  double span = glm::length(hi - lo);
  check(span > 1e-20);
  for (auto &t : f)
    for (auto &p : t)
      p = (p - center) / span;
  return f;
}

// Read only package-local PNGs. Never extract paths or follow external targets.
std::string embedded_preview(const std::string &path) {
  if (strcasecmp(std::filesystem::path(path).extension().c_str(), ".3mf"))
    return {};
  struct stat sb;
  if (stat(path.c_str(), &sb) || !S_ISREG(sb.st_mode) ||
      sb.st_size > 256 * 1024 * 1024)
    return {};
  std::string target, preview;
  bool model = false;
  for (int pass = 0; pass < 2; pass++) {
    std::unique_ptr<archive, decltype(&archive_read_free)> a(archive_read_new(),
                                                             archive_read_free);
    archive_read_support_format_zip_seekable(a.get());
    if (archive_read_open_filename(a.get(), path.c_str(), 65536) != ARCHIVE_OK)
      return {};
    archive_entry *e;
    int rank = 0, entries = 0;
    while (archive_read_next_header(a.get(), &e) == ARCHIVE_OK) {
      check(++entries < 10000);
      auto name = archive_entry_pathname(e);
      if (!name)
        continue;
      auto file = normalize(name);
      if (std::filesystem::path(file).extension() == ".model" &&
          archive_entry_size(e) > 0)
        model = true;
      int priority = file == "/_rels/.rels" ? 1 : 0;
      if (pass)
        priority = file == target                                         ? 3
                   : file == "/auxiliaries/.thumbnails/thumbnail_3mf.png" ? 2
                   : file == "/metadata/plate_1.png"                      ? 1
                                                                          : 0;
      if (priority <= rank)
        continue;
      auto size = archive_entry_size(e);
      if (size <= 0 || size > (pass ? 16 : 1) * 1024 * 1024)
        continue;
      std::string data(size, '\0');
      if (archive_read_data(a.get(), data.data(), size) != size)
        continue;
      rank = priority;
      if (pass)
        preview = std::move(data);
      else {
        auto doc = parse(data);
        auto root = xmlDocGetRootElement(doc.get());
        check(root);
        for (auto n = root->children; n; n = n->next)
          if (tag(n, "Relationship") &&
              attr(n, "Type").find("/metadata/thumbnail") !=
                  std::string::npos &&
              attr(n, "TargetMode") != "External") {
            auto t = normalize(attr(n, "Target"));
            if (std::filesystem::path(t).extension() == ".png")
              target = t;
          }
      }
    }
    if (!model)
      return {};
  }
  return preview;
}
