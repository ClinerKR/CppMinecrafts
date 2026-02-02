// ClassFileParser.h
// .class 파일의 최소한의 정보를 읽어 C++로 매핑 가능한 메타데이터를 반환한다.
// 주석: 복잡한 메서드 바디나 어트리뷰트는 무시하고 클래스명/필드 목록만 추출한다.

#ifndef CLASSFILE_CLASSFILEPARSER_H
#define CLASSFILE_CLASSFILEPARSER_H

#include <string>
#include <vector>
#include <memory>
#include <cstdint>

namespace ClassFile {

struct FieldInfo {
    std::string name;         // 필드 이름 (예: "health")
    std::string descriptor;   // 필드 디스크립터 (예: "I", "Ljava/lang/String;")
    uint16_t accessFlags;     // 접근 플래그 (public/private 등)
};

struct ClassMeta {
    std::string className;            // 예: net/minecraft/entity/Entity -> 변환 시 네임스페이스용으로 사용
    std::string superClassName;       // 슈퍼클래스(없으면 빈 문자열)
    std::vector<FieldInfo> fields;    // 필드 목록
};

class ClassFileParser {
public:
    ClassFileParser();
    ~ClassFileParser();

    // 파일 경로에서 .class 파싱. 예외 발생 가능.
    std::unique_ptr<ClassMeta> parseFromFile(const std::string& path);

private:
    // 내부 헬퍼들
    uint8_t readU1(const std::vector<uint8_t>& data, size_t& pos);
    uint16_t readU2(const std::vector<uint8_t>& data, size_t& pos);
    uint32_t readU4(const std::vector<uint8_t>& data, size_t& pos);

    // 상수풀에서 필요한 항목만 최소 구현
    struct CpEntry {
        enum Tag : uint8_t { Utf8 = 1, Integer=3, Float=4, Long=5, Double=6, Class=7, String=8, Fieldref=9, Methodref=10, InterfaceMethodref=11, NameAndType=12, MethodHandle=15, MethodType=16, Dynamic=17, InvokeDynamic=18, Module=19, Package=20 } tag;
        std::string utf8; // Utf8인 경우
        uint16_t name_index; // NameAndType 등에서 사용
        uint16_t descriptor_index;
        uint16_t name_index_for_class;
    };
};

} // namespace ClassFile

#endif // CLASSFILE_CLASSFILEPARSER_H
