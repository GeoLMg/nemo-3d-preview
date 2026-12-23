#pragma once
#include <array>
#include <glm/ext.hpp>
#include <glm/glm.hpp>
#include <string>
#include <vector>
using V = glm::dvec3;
using T = std::array<V, 3>;
std::vector<T> load(const std::string &path);
std::string embedded_preview(const std::string &path);
