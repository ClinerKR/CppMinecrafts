// main.cpp
// 마인크래프트 Java .class 파일들을 입력받아 C++ 구조체를 생성하는 CLI 툴
// 사용법: generator.exe <class_files_dir> <output_dir>
// 주의: .class 파일은 미리 JAR에서 추출해두어야 합니다.

#include <iostream>
#include <filesystem>
#include <vector>
#include <string>
#include <memory>
#include "classfile/ClassFileParser.h"
#include "generator/CppGenerator.h"

namespace fs = std::filesystem;

int main(int argc, char** argv) {
    // 간단한 인자 검사
    if (argc != 3) {
        std::cerr << "사용법: generator.exe <class_files_dir> <output_dir>\n";
        return 1;
    }

    fs::path classDir = argv[1];
    fs::path outDir = argv[2];

    if (!fs::exists(classDir) || !fs::is_directory(classDir)) {
        std::cerr << "에러: 클래스 파일 디렉터리가 존재하지 않거나 디렉터리가 아닙니다.\n";
        return 1;
    }

    if (!fs::exists(outDir)) {
        fs::create_directories(outDir);
    }

    // 모든 .class 파일 탐색
    std::vector<fs::path> classFiles;
    for (auto& p : fs::recursive_directory_iterator(classDir)) {
        if (!p.is_regular_file()) continue;
        if (p.path().extension() == ".class") {
            classFiles.push_back(p.path());
        }
    }

    if (classFiles.empty()) {
        std::cerr << "경고: .class 파일을 찾을 수 없습니다. JAR을 먼저 압축 해제하세요.\n";
        return 1;
    }

    // 파서 및 제너레이터 초기화
    ClassFile::ClassFileParser parser;
    Generator::CppGenerator generator;

    for (auto& cfPath : classFiles) {
        try {
            auto clazz = parser.parseFromFile(cfPath.string());
            // 출력 파일명은 패키지명 기반으로 구성
            std::string outHeader = (outDir / (clazz->className + ".h")).string();
            std::string outImpl   = (outDir / (clazz->className + ".cpp")).string();
            generator.generateClassFiles(*clazz, outHeader, outImpl);
            std::cout << "생성: " << outHeader << " / " << outImpl << "\n";
        } catch (const std::exception& ex) {
            std::cerr << "파싱 실패: " << cfPath << " -> " << ex.what() << "\n";
        }
    }

    std::cout << "완료: " << classFiles.size() << "개의 클래스 처리\n";
    return 0;
}
