#pragma once
#include <string>
#include <vector>
namespace lve {
class LvePipeline {
 public:
  LvePipeline(const std::string& vertFilePath, const std::string& fragFilePath);
  static std::vector<char> readFile(const std::string& filePath);
 private:
  void createGraphicsPipeline(const std::string& vert, const std::string& frag);
};
}
