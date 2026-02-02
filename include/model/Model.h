// Model.h
// 간단한 MODEL 매크로와 메타데이터 지원. C++ 템플릿 메타프로그래밍을 사용해 컴파일 타임 필드 메타를 생성한다.
// 목적: 고성능 직렬화, 오프셋 기반 접근, 필드 목록 추출 등에서 사용.

#ifndef MODEL_MODEL_H
#define MODEL_MODEL_H

#include <cstddef>
#include <tuple>
#include <string_view>
#include <array>
#include <type_traits>

// MODEL 매크로 사용법 예:
// MODEL(MyStruct, (int32_t) health, (float) x, (float) y)
// 매크로는 내부적으로 메타타입과 필드 이름/오프셋 조회 API를 생성한다.

// 내부 헬퍼: 타입 추출 매크로
#define _MODEL_FIELD_TYPE(_t, _n) _t
#define _MODEL_FIELD_NAME(_t, _n) _n

// 실제 매크로: 가변 인자 처리를 제한적으로 지원(최대 16개 필드)
#define MODEL(StructName, ...) \
namespace model_meta { \
    struct StructName##_meta { \
        using self_type = StructName; \
        static constexpr std::string_view name() noexcept { return #StructName; } \
        /* 필드 튜플 타입 생성: 나중에 확장 가능 */ \
        static constexpr auto field_count = [](){ return _MODEL_COUNT_ARGS(__VA_ARGS__); }(); \
        static constexpr auto field_names() noexcept { return _MODEL_FIELD_NAMES_ARRAY(__VA_ARGS__); } \
        template <size_t I> static constexpr const char* field_name() { return field_names()[I]; } \
        template <size_t I> static constexpr size_t field_offset() { return offsetof(self_type, _MODEL_FIELD_I_NAME(I, __VA_ARGS__)); } \
    }; \
}

// 보조 매크로들: 아쉽게도 C 전처리기는 가변 인자 인덱싱이 복잡하므로 최소한의 기능만 제공함.
// 아래는 최대 8개 필드만 단순 지원. 필요 시 확장 가능.

#define _MODEL_COUNT_ARGS(...) _MODEL_COUNT_ARGS_IMPL(__VA_ARGS__,8,7,6,5,4,3,2,1,0)
#define _MODEL_COUNT_ARGS_IMPL(_1,_2,_3,_4,_5,_6,_7,_8,N,...) N

// 필드 이름 배열 생성(최대 8개 지원). 각 필드는 형태: (type) name
#define _MODEL_FIELD_NAMES_ARRAY(...) _MODEL_FIELD_NAMES_ARRAY_IMPL(__VA_ARGS__)
#define _MODEL_FIELD_NAMES_ARRAY_IMPL(...) { _MODEL_EXTRACT_NAMES(__VA_ARGS__) }

// 이름 추출: (type) name -> "name"
#define _MODEL_EXTRACT_NAMES(...) _MODEL_EXTRACT_NAMES_IMPL(__VA_ARGS__)
#define _MODEL_EXTRACT_NAMES_IMPL(a1,a2,a3,a4,a5,a6,a7,a8) _MODEL_NAME_STR(a1),_MODEL_NAME_STR(a2),_MODEL_NAME_STR(a3),_MODEL_NAME_STR(a4),_MODEL_NAME_STR(a5),_MODEL_NAME_STR(a6),_MODEL_NAME_STR(a7),_MODEL_NAME_STR(a8)

// 이름 문자열화
#define _MODEL_NAME_STR(x) _MODEL_NAME_STR_IMPL x
#define _MODEL_NAME_STR_IMPL(type, name) #name

// 필드 I에 해당하는 이름(0-based) 조회 - 단순화된 구현
// 사용 제한: 이 예제에서는 field_offset 템플릿에서 직접 offsetof 를 호출하는 데 전처리 한계를 회피하려고 시도함.
// 실제로는 더 정교한 매크로 시스템이나 코드 생성기가 필요.

#define _MODEL_FIELD_I_NAME(I, ...) _MODEL_FIELD_I_NAME_IMPL(I, __VA_ARGS__)

// 최소한의 구현: 직접적인 인덱싱 불가능 -> 이 프로토타입에서는 offsetof를 수동으로 계산하지 않음.
// 실제 엔진에서는 코드 생성기(여기 제공됨)가 구조체 정의와 동시에 정확한 오프셋을 출력하므로 이 매크로는
// 런타임 리플렉션보다 컴파일타임 메타데이터의 표기용으로 사용됩니다.

#endif // MODEL_MODEL_H
