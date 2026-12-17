// Unreal 화면용 한국어 표시.
// 공용 코드(Engine/game: 무빙 목록, 트레이너 커맨드, 판정)의 문구는 raylib 샌드박스·테스트와 함께 쓰므로 영어로 두고,
// Unreal HUD 가 그릴 때 여기서 한국어로 바꾼다. 표에 없는 문구는 영어 그대로 보인다.
// 키 이름(W, Shift, Mouse L/R 등)과 숫자 단위(u/s, ms)는 바꾸지 않는다.
#pragma once

#include "CoreMinimal.h"

#include <string>

namespace MovePhysKo
{
	/// 고정 문구 (무빙 이름, 가이드 단계·팁, 커맨드 힌트·팁, 상황 표시, 난이도, 판정 등급, 구역 이름)
	FString Text(const char* En);
	inline FString Text(const std::string& En) { return Text(En.c_str()); }

	/// 키 조합 글자: "release W + A/D" → "W 떼기 + A/D" (커맨드 칸, 입력 묶음)
	FString Keys(const std::string& En);

	/// 커맨드 순서 검사의 실패 이유 (trainer.cpp CommandCheck)
	FString FailReason(const std::string& En);

	/// 무빙 성공 알림: "SLIDE JUMP  412 u/s" → "슬라이드 점프  412 u/s"
	FString Event(const std::string& En);
}
