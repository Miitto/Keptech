#include "keptech/shaders/info.hpp"
#include "keptech/shaders/shader.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

#include "keptech/shader_processor/shader-logger.hpp"
#include <execution>
#include <keptech/shader_processor/shader_processor.hpp>
#include <string>

using namespace kt::shader_processor;

void writeCode(std::ofstream& file, const kt::shaders::Shader& shader) {
  file << "    .code = {\n";
  for (size_t i = 0; i < shader.code.size(); ++i) {
#ifdef KT_VULKAN
    auto& code = shader.code;
#endif
#ifdef KT_DX12
    file << "    // Entry point " << i << "\n    {";
    size_t j = i;
    for (size_t i = 0; i < shader.code[j].size(); ++i) {
      auto& code = shader.code[j];
#endif
      if (i % 96 == 0) {
        file << "\n    ";
      }
      file << "0x" << std::hex << static_cast<uint32_t>(code[i]);
      if (i + 1 < code.size()) {
        file << ", ";
      }
#ifdef KT_DX12
    }
    file << "\n    },\n";
#endif
  }
  file << "\n},\n";
}

void writeStages(std::ofstream& file, const std::vector<kt::shaders::ShaderStage>& stages) {
  file << "    .stages = {\n";
  for (auto& stage : stages) {
    file << "        {.name = \"" << stage.name << "\", .stage = static_cast<::kt::shaders::ShaderStages>(" << std::dec
         << static_cast<uint32_t>(stage.stage) << ")},\n";
  }
  file << "    },\n";
}

void writeVertex(std::ofstream& file, const kt::shaders::Vertex& vertex) {
  file << "    .vertex = {\n        .topology = static_cast<::kt::shaders::PrimitiveTopology>(" << static_cast<uint32_t>(vertex.topology)
       << "),\n        .cullMode = static_cast<::kt::shaders::CullMode>(" << static_cast<uint32_t>(vertex.cullMode) << "),\n"
       << "        .layout = {\n";
  for (auto& buffer : vertex.layout) {
    file << "            {\n.layout = {\n";
    for (auto& entry : buffer.layout) {
      file << "                {.type = static_cast<::kt::shaders::DataType>(" << std::dec << static_cast<uint32_t>(entry.type) << "),\n"
           << "                 .semantic = \"" << entry.semantic << "\",\n"
           << "                 .semanticIndex = " << entry.semanticIndex << ",\n"
           << "                 .vIndex = " << entry.vIndex << "},\n";
    }
    file << "},\n            .inputRate = static_cast<::kt::shaders::InputRate>(" << std::dec << static_cast<uint32_t>(buffer.inputRate)
         << "),\n"
         << "            },\n";
  }
  file << "        },\n    },\n";
}

void writeFragment(std::ofstream& file, const kt::shaders::Fragment& fragment) {
  file << "    .fragment = {\n        .enableBlending = " << (fragment.enableBlending ? "true" : "false") << ",\n"
       << "        .srcColorBlendFactor = static_cast<::kt::shaders::BlendFactor>(" << std::dec
       << static_cast<uint32_t>(fragment.srcColorBlendFactor) << "),\n"
       << "        .dstColorBlendFactor = static_cast<::kt::shaders::BlendFactor>(" << std::dec
       << static_cast<uint32_t>(fragment.dstColorBlendFactor) << "),\n"
       << "        .depthWrite = " << (fragment.depthWrite ? "true" : "false") << ",\n    },\n";
}

void writeResources(std::ofstream& file, const kt::shaders::Resources& resources) {
  file << "{.sets = {\n";
  for (size_t i = 0; i < resources.sets.size(); ++i) {
    const auto& resource = resources.sets[i];

    file << "         ::kt::shaders::ResourceSet(std::move(std::vector<::kt::shaders::ResourceBinding>{\n";
    for (const auto& res : resource.resources) {
      file << "             ::kt::shaders::ResourceBinding{"
           << "              .name = \"" << res.name << "\",\n"
           << "              .type = static_cast<::kt::shaders::ShaderResourceType>(" << static_cast<uint32_t>(res.type) << "),\n"
           << "              .binding = " << res.binding << ",\n"
           << "              .count = " << res.count << ",\n"
           << "              .isPush = " << (res.isPush ? "true" : "false") << ",\n"
           << "              .bufferInfo = ::kt::shaders::BufferInfo{.sizeOrStride = " << res.bufferInfo.sizeOrStride << ",\n"
           << "               .fieldOffsets = {\n";
      for (const auto& offset : res.bufferInfo.fieldOffsets) {
        file << "                    {\"" << offset.first << "\", {" << offset.second.offset << ", " << offset.second.size << ", "
             << offset.second.stride << "}},\n";
      }
      file << "                }}},\n";
    }
    file << "         })),\n";
  }
  file << "    },\n    .pushConstants = {.size = " << std::dec << resources.pushConstants.size << ", .fieldOffsets = {\n";
  for (const auto& offset : resources.pushConstants.fieldOffsets) {
    file << "                {\"" << offset.first << "\", {" << offset.second.offset << ", " << offset.second.size << ", "
         << offset.second.stride << "}},\n";
  }
  file << "            }}},\n";
}

void writeFiles(std::string ns, std::filesystem::path header, std::filesystem::path source, std::string name,
                const kt::shaders::Shader& shader) {
  std::ofstream outHeader(header);
  std::ofstream outSource(source);

  if (!outHeader.is_open()) {
    throw std::runtime_error(fmt::format("Failed to open output header file: {}", header.string()));
  }

  if (!outSource.is_open()) {
    throw std::runtime_error(fmt::format("Failed to open output source file: {}", source.string()));
  }

  outHeader << "#pragma once\n\n#include <keptech/shaders/shader.hpp>\n";
  outHeader << "namespace " << ns << " {\n    extern const ::kt::shaders::Shader " << name << ";\n}\n";

  outSource << "#include \"" << header.filename().string() << "\"\n\n";
  outSource << "namespace " << ns << "{\n    const ::kt::shaders::Shader " << name << "{ .file = \"" << shader.file << "\",\n";

  writeCode(outSource, shader);

  writeStages(outSource, shader.stages);

  outSource << "    .info = {\n        .name = \"" << shader.info.name << "\",\n";

  writeVertex(outSource, shader.info.vertex);

  writeFragment(outSource, shader.info.fragment);

  outSource << "    .globalResources = ";
  writeResources(outSource, shader.info.globalResources);

  outSource << "}\n};\n}";
}

struct ShaderFileInfo {
  std::string name;
  std::vector<std::string> entryPoints;
  std::filesystem::path inputPath;
  std::filesystem::path outputHeader;
  std::filesystem::path outputSource;
  bool skipped = false;
};

struct ShaderInfo {
  std::string ns;
  std::filesystem::path workingDir;
  std::filesystem::path outputDir;
  std::vector<ShaderFileInfo> shaderFiles;
  std::vector<std::string> otherModules;
};

struct ShaderLibrary {
  std::string name;
  std::filesystem::path workingDir;
  std::vector<std::filesystem::path> shaderFiles;
  uint64_t lastWriteTime = 0;
  bool upToDate = false;
};

int parseShaderInfoFile(const std::filesystem::path& shaderInfoFilePath, const char* config, std::vector<ShaderInfo>& shaderInfos,
                        std::vector<ShaderLibrary>& shaderLibraries) {
  if (!std::filesystem::exists(shaderInfoFilePath)) {
    SHDR_CRITICAL("Shader info file does not exist: {}", shaderInfoFilePath.string());
    return 1;
  }

  std::ifstream shaderInfoFile(shaderInfoFilePath);
  if (!shaderInfoFile.is_open()) {
    SHDR_ERROR("Failed to open shader info file: {}", shaderInfoFilePath.string());
    return 1;
  }

  // Tokenize by whitespace
  shaderInfoFile >> std::ws;

  // Get next word as namespace
  std::string next;

  while (shaderInfoFile >> next) {

    if (next.empty()) {
      SHDR_ERROR("Shader info file {} is empty or invalid", shaderInfoFilePath.string());
      continue;
    }

    if (next == "BATCH") {
      std::filesystem::path baseOutputDir = shaderInfoFilePath.parent_path() / config / "gen" / "shaders";

      std::string ns;
      std::filesystem::path workingDir;
      std::filesystem::path outputDir = baseOutputDir;
      std::vector<ShaderFileInfo> shaderFiles;
      std::vector<std::string> otherModules;

      while (shaderInfoFile >> next) {

        if (next == "NAMESPACE") {
          shaderInfoFile >> ns;
        } else if (next == "OUTPUT_DIR") {
          shaderInfoFile >> outputDir;

          if (outputDir.empty()) {
            SHDR_ERROR("Invalid OUTPUT_DIR in shader info file {}: {}. Leave blank for default.", shaderInfoFilePath.string(),
                       outputDir.string());
            break;
          } else if (outputDir.is_relative()) {
            outputDir = baseOutputDir / outputDir;
          }
        } else if (next == "BASE_DIR") {
          shaderInfoFile >> workingDir;

          if (workingDir.empty() || workingDir.is_relative()) {
            SHDR_ERROR("Invalid BASE_DIR in shader info file {}: {}. Leave blank for default.", shaderInfoFilePath.string(),
                       workingDir.string());
            break;
          }
        } else if (next == "FILES") {
          while (shaderInfoFile >> next) {
            if (next == "END") {
              break;
            }
            shaderFiles.push_back({next, {}, {}});
          }
        } else if (next == "IMPORTS") {
          while (shaderInfoFile >> next) {
            if (next == "END") {
              break;
            }
            otherModules.push_back(next);
          }
        } else if (next == "END") {
          break;
        } else {
          SHDR_ERROR("Unknown directive in shader info file {}: {}. Did you forget to close the previous block with 'END'?",
                     shaderInfoFilePath.string(), next);
          break;
        }
      }

      if (workingDir.empty()) {
        SHDR_ERROR("BASE_DIR is not specified in shader info file {}. Please specify a base directory using the 'BASE_DIR' directive.",
                   shaderInfoFilePath.string());
        break;
      }

      shaderInfos.push_back({ns, workingDir, outputDir, shaderFiles, otherModules});

    } else if (next == "LIBRARY") {
      std::string name;
      std::filesystem::path workingDir;
      std::vector<std::filesystem::path> shaderFiles;

      while (shaderInfoFile >> next) {

        if (next == "NAME") {
          shaderInfoFile >> name;
        } else if (next == "BASE_DIR") {
          shaderInfoFile >> workingDir;
        } else if (next == "INCLUDES") {
          while (shaderInfoFile >> next) {
            if (next == "END") {
              break;
            }
            shaderFiles.push_back(next);
          }
        } else if (next == "END") {
          break;
        } else {
          SHDR_ERROR("Unknown directive in shader info file {}: {}. Did you forget to close the previous block with 'END'?",
                     shaderInfoFilePath.string(), next);
          break;
        }
      }

      if (name.empty()) {
        SHDR_ERROR("Library name is empty in shader info file {}. Please specify a name using the 'NAME' directive. This should be the "
                   "name of the primary file in the library.",
                   shaderInfoFilePath.generic_string());
        continue;
      } else if (workingDir.empty() || workingDir.is_relative()) {
        SHDR_ERROR("Invalid BASE_DIR in shader info file {}: {}. Leave blank for default.", shaderInfoFilePath.string(),
                   workingDir.string());
        break;
      } else if (shaderFiles.empty()) {
        SHDR_ERROR(
            "No shader files specified in shader info file {}. Please specify at least one shader file using the 'INCLUDES' directive.",
            shaderInfoFilePath.generic_string());
        continue;
      }

      shaderLibraries.push_back({name, workingDir, shaderFiles});
    } else {
      SHDR_ERROR("Unknown directive in shader info file {}: {}. Did you forget to close the previous block with 'END'?",
                 shaderInfoFilePath.string(), next);
      break;
    }
  }
  return 0;
}

int getSessionConfig(int argc, char** argv, SessionConfig& config, uint32_t& argOffset) {
  argOffset = 1;

  while (argOffset < argc && argv[argOffset][0] == '-') {
    if (argv[argOffset][1] == 'd') {
      config.debugInfo = true;
    } else if (argv[argOffset][1] == 'O' || argv[argOffset][1] == 'o') {
      uint32_t optimizationLevelNum = argv[argOffset][2] - '0';
      switch (optimizationLevelNum) {
      case 0:
        config.optimizationLevel = OptimizationLevel::None;
        break;
      case 1:
        config.optimizationLevel = OptimizationLevel::Basic;
        break;
      case 2:
      case 3:
        config.optimizationLevel = OptimizationLevel::Aggressive;
        break;
      default:
        SHDR_ERROR("Invalid optimization level: {}. Must be 0, 1, 2, or 3.", argv[argOffset][2]);
        return 1;
      }
    } else {
      SHDR_ERROR("Unknown option: {}", argv[argOffset]);
      return 1;
    }
    ++argOffset;
  }

  return 0;
}

int main(int argc, char** argv) {
  SessionConfig config{};
  uint32_t argOffset = 0;
  int sessionConfigResult = getSessionConfig(argc, argv, config, argOffset);
  if (sessionConfigResult != 0) {
    SHDR_CRITICAL("Failed to get session config from command line arguments.");
    return sessionConfigResult;
  }

  if (argc - argOffset != 2) {
    SHDR_CRITICAL("Invalid number of arguments. Expected 1 argument: <shader info paths file> <config>");
    return 1;
  }

  kt::shader_processor::init();

  std::vector<ShaderInfo> shaderInfos;
  std::vector<ShaderLibrary> shaderLibraries;
  int result = parseShaderInfoFile(argv[argOffset], argv[1 + argOffset], shaderInfos, shaderLibraries);
  if (result != 0) {
    SHDR_CRITICAL("Failed to parse shader info file: {}", argv[1]);
    return result;
  }

  for (const auto& shaderInfo : shaderInfos) {
    config.includePaths.push_back(shaderInfo.workingDir.generic_string());
  }

  CompilerSession session(config);

  std::filesystem::path cachePath = std::filesystem::path(argv[argOffset]).parent_path() / argv[1 + argOffset] / "cache.txt";

  if (!std::filesystem::exists(cachePath)) {
    std::error_code ec;
    std::filesystem::create_directories(cachePath.parent_path(), ec);
    if (ec) {
      SHDR_ERROR("Failed to create cache directory {}: {}\n", cachePath.string(), ec.message());
      spdlog::shutdown();
      return 1;
    }
    std::ofstream cacheFile(cachePath);
  }

  {
    std::ifstream cacheFile(cachePath);

    if (!cacheFile.is_open()) {
      SHDR_ERROR("Failed to open cache file: {}\n", cachePath.string());
      spdlog::shutdown();
      return 1;
    }

    for (auto& shaderLibrary : shaderLibraries) {
      for (const auto& shaderFile : shaderLibrary.shaderFiles) {
        auto file = shaderFile;
        file += ".slang";
        std::filesystem::path shaderFilePath = (shaderLibrary.workingDir / file);
        if (!std::filesystem::exists(shaderFilePath)) {
          SHDR_ERROR("Shader file does not exist: {}", shaderFilePath.string());
          spdlog::shutdown();
          return 1;
        }

        auto shaderFileTimestamp = std::filesystem::last_write_time(shaderFilePath).time_since_epoch().count();

        shaderLibrary.lastWriteTime = std::max(shaderLibrary.lastWriteTime, static_cast<uint64_t>(shaderFileTimestamp));
      }
    }

    std::string cacheLine;
    while (std::getline(cacheFile, cacheLine)) {
      std::string libName;
      uint64_t libTimestamp = 0;
      std::istringstream cacheLineStream(cacheLine);
      cacheLineStream >> libName >> libTimestamp;

      auto it = std::find_if(shaderLibraries.begin(), shaderLibraries.end(),
                             [&libName](const ShaderLibrary& lib) { return lib.name == libName; });
      if (it != shaderLibraries.end()) {
        if (it->lastWriteTime <= libTimestamp) {
          it->upToDate = true;
        }
      }
    }
  }

  {
    std::ofstream cacheFileOut(cachePath, std::ios::trunc);
    if (!cacheFileOut.is_open()) {
      SHDR_ERROR("Failed to open cache file for writing: {}\n", cachePath.string());
      spdlog::shutdown();
      return 1;
    }

    for (const auto& shaderLibrary : shaderLibraries) {
      cacheFileOut << shaderLibrary.name << " " << shaderLibrary.lastWriteTime << "\n";
    }
  }

  std::unordered_map<std::string, Slang::ComPtr<slang::IModule>> modules;

  for (auto& shaderInfo : shaderInfos) {
    for (auto& shaderFileInfo : shaderInfo.shaderFiles) {
      shaderFileInfo.inputPath = (shaderInfo.workingDir / shaderFileInfo.name).replace_extension(".slang");

      if (!std::filesystem::exists(shaderFileInfo.inputPath)) {
        SHDR_ERROR("Input file does not exist: {}", shaderFileInfo.inputPath.string());
        return 1;
      }

      shaderFileInfo.outputHeader = (shaderInfo.outputDir / shaderFileInfo.name).replace_extension("hpp");
      shaderFileInfo.outputSource = (shaderInfo.outputDir / shaderFileInfo.name).replace_extension("cpp");

      auto inputTimestamp = std::filesystem::last_write_time(shaderFileInfo.inputPath);
      auto outputHeaderTimestamp = std::filesystem::exists(shaderFileInfo.outputHeader)
                                       ? std::filesystem::last_write_time(shaderFileInfo.outputHeader)
                                       : std::filesystem::file_time_type::min();

      bool fileUpToDate = inputTimestamp <= outputHeaderTimestamp;
      bool libraryUpToDate = true;
      for (const auto& moduleName : shaderInfo.otherModules) {
        auto it = std::find_if(shaderLibraries.begin(), shaderLibraries.end(),
                               [&moduleName](const ShaderLibrary& lib) { return lib.name == moduleName; });
        if (it != shaderLibraries.end()) {
          if (!it->upToDate) {
            SHDR_DEBUG("Shader file {} depends on library {} which is not up to date.", shaderFileInfo.name, moduleName);
            libraryUpToDate = false;
            break;
          }
        } else {
          SHDR_ERROR("Shader file {} depends on library {} which is not listed in the shader info file.", shaderFileInfo.name, moduleName);
          return 1;
        }
      }

      if (fileUpToDate && libraryUpToDate) {
        shaderFileInfo.skipped = true;
        continue;
      }

      Slang::ComPtr<slang::IModule> inputModule;
      try {
        auto [inputMod, inputDiag] =
            session.loadModuleFromSource(shaderFileInfo.name.c_str(), shaderFileInfo.inputPath.generic_string().c_str());
        if (inputDiag)
          SHDR_WARN("Input diagnostic: {}\n", static_cast<const char*>(inputDiag->getBufferPointer()));
        if (!inputMod) {
          SHDR_ERROR("Failed to load input module.\n");
          spdlog::shutdown();
          return 3;
        }
        inputModule = inputMod;
      } catch (const std::exception& e) {
        SHDR_ERROR("Shader load error while loading {}: {}\n", shaderFileInfo.name, e.what());
        spdlog::shutdown();
        return 4;
      }

      if (modules.contains(shaderFileInfo.name)) {
        SHDR_ERROR("Duplicate shader module name: {}. Each shader module must have a unique name.", shaderFileInfo.name);
        spdlog::shutdown();
        return 5;
      }

      modules[shaderFileInfo.name] = inputModule;
    }
  }

  std::vector<std::tuple<Program, kt::shaders::Shader, std::string, ShaderFileInfo>> compiledShaders;
  for (const auto& shaderInfo : shaderInfos) {
    if (!std::filesystem::exists(shaderInfo.outputDir)) {
      std::error_code ec;
      if (!std::filesystem::create_directories(shaderInfo.outputDir, ec)) {
        SHDR_ERROR("Failed to create output directory {}: {}\n", shaderInfo.outputDir.string(), ec.message());
        spdlog::shutdown();
        return 8;
      }
    }

    for (const auto& shaderFileInfo : shaderInfo.shaderFiles) {
      if (shaderFileInfo.skipped) {
        continue;
      }

      auto inputModule = modules[shaderFileInfo.name];

      auto link = [&]() -> std::expected<Program, int> {
        try {
          auto [program, diag] = session.link(inputModule);
          if (diag)
            SHDR_WARN("Link diagnostic: {}\n", static_cast<const char*>(diag->getBufferPointer()));
          if (!program.valid()) {
            SHDR_ERROR("Failed to link program.\n");
            return std::unexpected(5);
          }

          return program;
        } catch (const std::exception& e) {
          SHDR_ERROR("Shader link error: {}\n", e.what());
          return std::unexpected(6);
        };
      };

      auto programRes = link();
      if (!programRes) {
        spdlog::shutdown();
        return programRes.error();
      }
      auto& program = programRes.value();

      auto res = program.toShader(shaderFileInfo.name.c_str(), shaderFileInfo.inputPath.string().c_str());
      if (!res) {
        SHDR_ERROR("Failed to convert program to shader: {}\n", res.error());
        spdlog::shutdown();
        return 7;
      }

      auto& [shader, shaderDiag] = res.value();

      if (shaderDiag) {
        SHDR_WARN("Shader diagnostic: {}\n", static_cast<const char*>(shaderDiag->getBufferPointer()));
      }

      shader.file = shaderFileInfo.inputPath.generic_string();

      compiledShaders.push_back({std::move(program), std::move(shader), shaderInfo.ns, shaderFileInfo});
    }
  }

  // Reflection can be done in parallel
  std::for_each(std::execution::par, compiledShaders.begin(), compiledShaders.end(), [&](auto& pair) {
    auto& [program, shader, ns, shaderFileInfo] = pair;

    program.reflect(shader);

    writeFiles(ns, shaderFileInfo.outputHeader, shaderFileInfo.outputSource, shaderFileInfo.name, shader);
  });

  return 0;
}
