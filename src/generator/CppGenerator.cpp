// CppGenerator.cpp
// Java 디스크립터를 C++ 타입으로 매핑하고, 간단한 구조체 + 모델 메타코드 생성

#include "generator/CppGenerator.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

using namespace Generator;
using namespace ClassFile;

CppGenerator::CppGenerator() {}
CppGenerator::~CppGenerator() {}

static std::string descriptorObjectToName(const std::string& desc) {
    // Ljava/lang/String; -> java_lang_String
    if (desc.size() >= 2 && desc[0] == 'L' && desc.back() == ';') {
        std::string inner = desc.substr(1, desc.size() - 2);
        for (auto& c : inner) if (c == '/') c = '_';
        return inner;
    }
    return desc;
}

std::string CppGenerator::mapDescriptorToCppType(const std::string& descriptor) {
    // 단순 매핑 규칙: 원시 타입은 대응, 객체는 핸들/참조(std::string 또는 Handle)
    if (descriptor.empty()) return "void";
    char c = descriptor[0];
    switch (c) {
        case 'B': return "int8_t";   // byte
        case 'C': return "char";     // char (UTF-16 이슈 주의)
        case 'D': return "double";   // double
        case 'F': return "float";    // float
        case 'I': return "int32_t";  // int
        case 'J': return "int64_t";  // long
        case 'S': return "int16_t";  // short
        case 'Z': return "bool";     // boolean
        case 'L': { // 객체 타입
            std::string obj = descriptorObjectToName(descriptor);
            // 자주 쓰이는 타입을 문자열/핸들로 매핑
            if (obj == "java_lang_String") return "std::string";
            // 기타 객체는 핸들(경량 레퍼런스)로 매핑
            return "uint32_t /*handle:" + obj + "*/";
        }
        case '[': // 배열: map to vector of element
        {
            // 대괄호 뒤의 타입을 재귀 매핑(간단화)
            std::string elem = descriptor.substr(1);
            return "std::vector<" + mapDescriptorToCppType(elem) + ">";
        }
        default:
            return "/*unknown*/ void*";
    }
}

std::string CppGenerator::sanitizeIdentifier(const std::string& in) {
    std::string out = in;
    for (auto& c : out) {
        if (!(std::isalnum((unsigned char)c) || c == '_')) c = '_';
    }
    // 이름이 숫자로 시작하면 접두사 추가
    if (!out.empty() && std::isdigit((unsigned char)out[0])) out = "_" + out;
    return out;
}

void CppGenerator::generateClassFiles(const ClassMeta& meta,
                                      const std::string& headerPath,
                                      const std::string& implPath) {
    std::ofstream h(headerPath, std::ios::trunc);
    std::ofstream cpp(implPath, std::ios::trunc);
    if (!h || !cpp) throw std::runtime_error("출력 파일을 열 수 없습니다.");

    // 헤더 파일: include 가드
    std::string guard = "__" + meta.className + "_H__";
    std::transform(guard.begin(), guard.end(), guard.begin(), [](unsigned char c){ return std::toupper(c); });

    h << "// 자동 생성된 파일 - Java 클래스 '" << meta.className << "' -> C++ 구조체\n";
    h << "// 주석: 이 파일은 제너레이터가 생성했습니다. 필요시 수동으로 수정하세요.\n\n";
    h << "#pragma once\n\n";
    h << "#include <cstdint>\n#include <string>\n#include <vector>\n#include \"memory/MemoryPool.h\"\n#include \"model/Model.h\"\n\n";

    // 네임스페이스(패키지 구분 대체)
    h << "namespace mc_generated {\n\n";

    // 구조체 선언
    std::string structName = sanitizeIdentifier(meta.className);
    h << "/// " << structName << " - Java 클래스 '" << meta.className << "'에서 생성된 POD 구조체\n";
    h << "struct " << structName << " {\n";
    h << "    // 주의: 필드 레이아웃은 자동 매핑 규칙에 따릅니다. 수동 정렬/패딩 최적화 가능\n";
    for (const auto& f : meta.fields) {
        std::string cppType = mapDescriptorToCppType(f.descriptor);
        std::string name = sanitizeIdentifier(f.name);
        h << "    " << cppType << " " << name << ";\n";
    }
    // 생성자/기본 초기화 (성능상 간단히 둠)
    h << "};\n\n";

    // MODEL 매크로 사용 예시
    h << "// MODEL 매크로로 메타데이터 생성(리플렉션/직렬화/버전 관리에 사용)\n";
    h << "MODEL(" << structName;
    // 필드 목록
    h << ",\n";
    for (size_t i = 0; i < meta.fields.size(); ++i) {
        auto& f = meta.fields[i];
        h << "      (" << mapDescriptorToCppType(f.descriptor) << ") " << sanitizeIdentifier(f.name);
        if (i + 1 < meta.fields.size()) h << ",\n";
    }
    h << ");\n\n";

    // MemoryPool typedef
    h << "// 메모리풀: 캐시 친화적 고성능 할당을 위한 간단한 템플릿 사용 예\n";
    h << "using " << structName << "Pool = memory::MemoryPool<" << structName << ">;\n\n";

    h << "} // namespace mc_generated\n";

    h.close();

    // CPP 파일: 간단한 초기화/풀 인스턴스
    cpp << "// 구현 파일: " << meta.className << "\n";
    cpp << "#include \"" << headerPath.substr(headerPath.find_last_of("/\\\\") + 1) << "\"\n\n";
    cpp << "using namespace mc_generated;\n\n";
    cpp << "// 전역 풀(샘플): 게임 런타임에서 적절한 컨테이너로 관리하세요.\n";
    cpp << "static " << structName << "Pool g_" << structName << "_pool(1024);\n\n";
    cpp << "// 간단한 팩토리 예시\n";
    cpp << structName << "* create_" << structName << "() {\n";
    cpp << "    return g_" << structName << "_pool.acquire();\n";
    cpp << "}\n\n";
    cpp << "void destroy_" << structName << "(" << structName << "* p) {\n";
    cpp << "    g_" << structName << "_pool.release(p);\n";
    cpp << "}\n";

    cpp.close();
}
