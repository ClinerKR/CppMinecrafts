// ClassFileParser.cpp
// 최소한의 ClassFile 파서 구현. Java 클래스의 필드 목록을 추출한다.

#include "classfile/ClassFileParser.h"
#include <fstream>
#include <stdexcept>
#include <sstream>
#include <cstring>
#include <iostream>

using namespace ClassFile;

ClassFileParser::ClassFileParser() {}
ClassFileParser::~ClassFileParser() {}

static std::vector<uint8_t> loadFileBytes(const std::string& path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs) throw std::runtime_error("파일을 열 수 없습니다: " + path);
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    return data;
}

uint8_t ClassFileParser::readU1(const std::vector<uint8_t>& data, size_t& pos) {
    if (pos + 1 > data.size()) throw std::runtime_error("파일 형식 오류 (u1)");
    return data[pos++];
}

uint16_t ClassFileParser::readU2(const std::vector<uint8_t>& data, size_t& pos) {
    if (pos + 2 > data.size()) throw std::runtime_error("파일 형식 오류 (u2)");
    uint16_t v = (data[pos] << 8) | data[pos+1];
    pos += 2;
    return v;
}

uint32_t ClassFileParser::readU4(const std::vector<uint8_t>& data, size_t& pos) {
    if (pos + 4 > data.size()) throw std::runtime_error("파일 형식 오류 (u4)");
    uint32_t v = (data[pos] << 24) | (data[pos+1] << 16) | (data[pos+2] << 8) | data[pos+3];
    pos += 4;
    return v;
}

std::unique_ptr<ClassMeta> ClassFileParser::parseFromFile(const std::string& path) {
    auto data = loadFileBytes(path);
    size_t pos = 0;

    // 마법수 확인
    uint32_t magic = readU4(data, pos);
    if (magic != 0xCAFEBABE) throw std::runtime_error("잘못된 .class 파일(마법수 불일치)");

    // 버전 스킵
    uint16_t minor = readU2(data, pos);
    uint16_t major = readU2(data, pos);
    (void)minor; (void)major;

    // 상수풀 파싱(필요한 태그만)
    uint16_t cpCount = readU2(data, pos);
    std::vector<CpEntry> cp(cpCount);
    for (uint16_t i = 1; i < cpCount; ++i) {
        uint8_t tag = readU1(data, pos);
        cp[i].tag = static_cast<CpEntry::Tag>(tag);
        switch (tag) {
            case CpEntry::Utf8: {
                uint16_t len = readU2(data, pos);
                if (pos + len > data.size()) throw std::runtime_error("상수풀 Utf8 길이 오류");
                cp[i].utf8.assign(reinterpret_cast<const char*>(&data[pos]), len);
                pos += len;
                break;
            }
            case CpEntry::Integer:
            case CpEntry::Float:
                readU4(data, pos);
                break;
            case CpEntry::Long:
            case CpEntry::Double:
                readU4(data, pos);
                readU4(data, pos);
                // long/double은 두 인덱스 차지
                ++i;
                break;
            case CpEntry::Class:
                cp[i].name_index_for_class = readU2(data, pos);
                break;
            case CpEntry::String:
                readU2(data, pos);
                break;
            case CpEntry::Fieldref:
            case CpEntry::Methodref:
            case CpEntry::InterfaceMethodref:
                readU2(data, pos); // class_index
                readU2(data, pos); // name_and_type_index
                break;
            case CpEntry::NameAndType:
                cp[i].name_index = readU2(data, pos);
                cp[i].descriptor_index = readU2(data, pos);
                break;
            case 15: // MethodHandle
                readU1(data, pos); // reference_kind
                readU2(data, pos); // reference_index
                break;
            case 16: // MethodType
                readU2(data, pos); // descriptor_index
                break;
            case 17: // Dynamic (jdk11+)
            case 18: // InvokeDynamic
                readU2(data, pos); // bootstrap_method_attr_index
                readU2(data, pos); // name_and_type_index
                break;
            case 19: // Module
            case 20: // Package
                readU2(data, pos); // name_index
                break;
            default:
                // 알 수 없는 태그는 안전하게 예외 대신 스킵
                throw std::runtime_error("지원하지 않는 상수풀 태그: " + std::to_string(tag));
        }
    }

    // 접근 플래그 / this_class / super_class
    readU2(data, pos);
    uint16_t this_class = readU2(data, pos);
    uint16_t super_class = readU2(data, pos);

    std::string className;
    if (cp[this_class].tag == CpEntry::Class) {
        uint16_t nameIdx = cp[this_class].name_index_for_class;
        className = cp[nameIdx].utf8;
    }

    std::string superName;
    if (super_class != 0 && cp[super_class].tag == CpEntry::Class) {
        uint16_t nameIdx = cp[super_class].name_index_for_class;
        superName = cp[nameIdx].utf8;
    }

    // 인터페이스 스킵
    uint16_t interfacesCount = readU2(data, pos);
    for (uint16_t i = 0; i < interfacesCount; ++i) readU2(data, pos);

    // 필드 파싱
    uint16_t fieldsCount = readU2(data, pos);
    std::vector<FieldInfo> fields;
    for (uint16_t i = 0; i < fieldsCount; ++i) {
        uint16_t access = readU2(data, pos);
        uint16_t name_index = readU2(data, pos);
        uint16_t desc_index = readU2(data, pos);
        uint16_t attrs = readU2(data, pos);
        // 속성은 무시하고 스킵
        for (uint16_t a = 0; a < attrs; ++a) {
            uint16_t attrNameIdx = readU2(data, pos);
            uint32_t attrLen = readU4(data, pos);
            pos += attrLen;
        }
        FieldInfo fi;
        fi.accessFlags = access;
        fi.name = (name_index < cp.size()) ? cp[name_index].utf8 : std::string("unknown");
        fi.descriptor = (desc_index < cp.size()) ? cp[desc_index].utf8 : std::string("");
        fields.push_back(fi);
    }

    // 메서드와 어트리뷰트는 생략(간단화)
    // ... 메서드 카운트 스킵
    // uint16_t methodsCount = readU2(data, pos); // optional

    auto meta = std::make_unique<ClassMeta>();
    // 패키지 구분을 네임스페이스 스타일로 바꾸기: '/' -> '::'가 아닌 파일명 안전화(단순화)
    // 예: net/minecraft/entity/Entity -> net_minecraft_entity_Entity
    auto safeName = className;
    for (auto& c : safeName) if (c == '/') c = '_';
    meta->className = safeName;
    meta->superClassName = superName;
    meta->fields = std::move(fields);

    return meta;
}
