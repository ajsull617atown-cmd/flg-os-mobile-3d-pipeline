#include "lve_pipeline.hpp"
#include <fstream>
#include <stdexcept>
#include <iostream>
namespace lve {
std::vector<char> LvePipeline::readFile(const std::string& filePath) {
  std::ifstream file{filePath, std::ios::ate | std::ios::binary};
  if (!file.is_open()) throw std::runtime_error("FLG: failed to open file: " + filePath);
  size_t fileSize = static_cast<size_t>(file.tellg());
  std::vector<char> buffer(fileSize);
  file.seekg(0); file.read(buffer.data(), fileSize); file.close();
  return buffer;
}
LvePipeline::LvePipeline(const std::string& vert, const std::string& frag) {
  createGraphicsPipeline(vert, frag);
}
void LvePipeline::createGraphicsPipeline(const std::string& v, const std::string& f) {
  auto vertCode = readFile(v);
  auto fragCode = readFile(f);
}
}
