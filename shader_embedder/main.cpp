#include "keptech/shaders/info.hpp"
#include "keptech/shaders/shader.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>

#include "keptech/shader_processor/shader-logger.hpp"
#include <keptech/shader_processor/shader_processor.hpp>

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

void printBatchUsage() {
  SHDR_INFO("Batch mode usage: shadder_embedder --batch [-d] [-O<opt level>] <namespace> <working directory> <output directory> <shader "
            "files...>");
  SHDR_INFO("  -d: Enable debug info");
  SHDR_INFO("  -O<opt level>: Set optimization level. <opt level> is a number from 0 to 3. Default is 0 for Debug builds and 3 for Release "
            "builds.");
  SHDR_INFO("  <namespace>: The namespace to use for the generated shader code. Set to :: for global namespace.");
  SHDR_INFO("  <working directory>: The directory containing the shader files.");
  SHDR_INFO("  <output directory>: The directory where the generated shader code will be placed.");
  SHDR_INFO("  <shader files...>: The shader files to compile. These should be relative to the working directory. If the files have no "
            "extension, .slang will be appended.");
}

int runBatch(int argc, char** argv) {
  SessionConfig config{};

  uint32_t argOffset = 2;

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
        printBatchUsage();
        spdlog::shutdown();
        return 1;
      }
    } else {
      SHDR_ERROR("Unknown option: {}", argv[argOffset]);
      printBatchUsage();
      spdlog::shutdown();
      return 1;
    }
    ++argOffset;
  }

  if (argc - argOffset < 4) {
    SHDR_ERROR("Insufficient arguments for batch mode.");
    printBatchUsage();
    spdlog::shutdown();
    return 1;
  }

  const char* ns = argv[argOffset++];
  std::filesystem::path workingDir = argv[argOffset++];
  std::filesystem::path outputDir = argv[argOffset++];

  config.includePaths.push_back(workingDir.string());

  CompilerSession session(config);

  while (argOffset < argc) {
    const char* shaderFile = argv[argOffset++];
    std::filesystem::path shaderFilePath(shaderFile);
    if (shaderFilePath.extension().empty()) {
      shaderFilePath.replace_extension(".slang");
    }

    auto fileName = shaderFilePath.filename().string();

    std::filesystem::path inputPath = workingDir / shaderFilePath;
    if (!std::filesystem::exists(inputPath)) {
      SHDR_ERROR("Input file does not exist: {}", inputPath.string());
      spdlog::shutdown();
      return 1;
    }

    std::filesystem::path outputHeader = (outputDir / std::filesystem::path(fileName).stem()).replace_extension("hpp");
    std::filesystem::path outputSource = (outputDir / std::filesystem::path(fileName).stem()).replace_extension("cpp");

    auto inputTimestamp = std::filesystem::last_write_time(inputPath);
    auto outputTimestamp =
        std::filesystem::exists(outputHeader) ? std::filesystem::last_write_time(outputHeader) : std::filesystem::file_time_type::min();

    if (outputTimestamp >= inputTimestamp) {
      SHDR_INFO("Skipping {} as it is up to date.", shaderFile);
      continue;
    }

    Slang::ComPtr<slang::IModule> inputModule;
    try {
      auto [inputMod, inputDiag] = session.loadModule(inputPath.string().c_str());
      if (inputDiag)
        SHDR_WARN("Input diagnostic: {}\n", (char*)inputDiag->getBufferPointer());
      if (!inputMod) {
        SHDR_ERROR("Failed to load input module.\n");
        spdlog::shutdown();
        return 3;
      }
      inputModule = inputMod;
    } catch (const std::exception& e) {
      SHDR_ERROR("Shader load error: {}\n", e.what());
      spdlog::shutdown();
      return 4;
    }

    auto link = [&]() -> std::expected<Program, int> {
      try {
        auto [program, diag] = session.link(inputModule);
        if (diag)
          SHDR_WARN("Link diagnostic: {}\n", (char*)diag->getBufferPointer());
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

    auto res = program.toShader(fileName.c_str(), inputPath.string().c_str());
    if (!res) {
      SHDR_ERROR("Failed to convert program to shader: {}\n", res.error());
      spdlog::shutdown();
      return 7;
    }

    auto& [shader, shaderDiag] = res.value();

    if (shaderDiag) {
      SHDR_WARN("Shader diagnostic: {}\n", (char*)shaderDiag->getBufferPointer());
    }

    shader.file = inputPath.generic_string();

    writeFiles(ns, outputHeader, outputSource, std::filesystem::path(fileName).stem().string(), shader);
  }

  return 0;
}

int main(int argc, char** argv) {
  if (argc == 0) {
    SHDR_INFO("Shader Embedder - Keptech\n");
    printBatchUsage();
    spdlog::shutdown();
    return 1;
  }

  kt::shader_processor::init();

  bool isBatchMode = false;

  if (strncmp(argv[1], "--batch", 7) == 0) {
    return runBatch(argc, argv);
  }

  SHDR_CRITICAL("No mode specified. Use --batch for batch mode.");
  printBatchUsage();
  return 1;
}
