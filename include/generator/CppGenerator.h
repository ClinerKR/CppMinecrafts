// CppGenerator.h
// ClassMeta를 받아 C++ 헤더/구현 파일을 생성한다.
// 생성되는 코드는 MODEL 매크로 및 MemoryPool 사용 예시를 포함한다.

#ifndef GENERATOR_CPPGENERATOR_H
#define GENERATOR_CPPGENERATOR_H

#include "../classfile/ClassFileParser.h"
#include <string>

namespace Generator {

class CppGenerator {
public:
    CppGenerator();
    ~CppGenerator();

    // meta 정보를 받아서 headerPath(.h)와 implPath(.cpp)를 생성한다.
    void generateClassFiles(const ClassFile::ClassMeta& meta,
                            const std::string& headerPath,
                            const std::string& implPath);

private:
    // 자주 쓰이는 매핑 및 헬퍼
    std::string mapDescriptorToCppType(const std::string& descriptor);
    std::string sanitizeIdentifier(const std::string& in);
};

} // namespace Generator

#endif // GENERATOR_CPPGENERATOR_H
