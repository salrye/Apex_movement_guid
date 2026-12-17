# Apex Movement Guide

![C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![Unreal Engine 5.8](https://img.shields.io/badge/Unreal%20Engine-5.8-0E1128?logo=unrealengine&logoColor=white)
![raylib](https://img.shields.io/badge/raylib-sandbox-black)
![CMake](https://img.shields.io/badge/CMake-3.20%2B-064F8C?logo=cmake&logoColor=white)
![Platform](https://img.shields.io/badge/platform-Windows-0078D6?logo=windows&logoColor=white)

## Apex Legends 란?

**Apex Legends** 는 Respawn Entertainment 가 개발하고 EA 가 2019년에 출시한 무료 배틀로얄 FPS 게임이다.
3인 1팀으로 고유 능력을 가진 '레전드'를 골라 싸우며, 슬라이드·버니합·벽점프 같은 빠르고 자유로운 **무브먼트** 로 유명하다.

## 만든 이유

에펙 무빙은 매드무비로 보면 멋지지만, 실제로 따라 하려면 입력 순서와 타이밍이 몇 프레임 단위로 맞아야 한다.
게임 안에서는 내가 무엇을 틀렸는지(너무 빨랐는지, 늦었는지, 속도가 모자랐는지) 알려 주지 않아서 혼자 연습하기 어렵다.

그래서 무빙의 물리를 직접 재현한 엔진을 만들고, 누른 키와 타이밍을 화면에 보여 주며 기술 성공 여부를 판정해 주는 **연습용 샌드박스** 를 만들었다.

> Apex 의 엔진 코드를 복사한 것이 아니라, 관찰 가능한 동작을 참고한 근사 구현이다.
> 게임 에셋(캐릭터, 맵, 로고)은 사용하지 않는다.

## 이런 무빙을 목표로

<table>
  <tr>
    <td align="center" width="50%">
      <a href="https://www.youtube.com/watch?v=__X16AxfJNo">
        <img src="https://img.youtube.com/vi/__X16AxfJNo/hqdefault.jpg" alt="Movement compilation: superglide & tap strafing">
      </a>
      <br><sub>10 Minutes of Best MOVEMENT Compilation — Superglide &amp; Tap Strafing</sub>
    </td>
    <td align="center" width="50%">
      <a href="https://www.youtube.com/watch?v=k2iVpUDCg7M">
        <img src="https://img.youtube.com/vi/k2iVpUDCg7M/hqdefault.jpg" alt="Lurch Strafes #1 movement montage">
      </a>
      <br><sub>Lurch Strafes #1 — 한국 무빙 탑 레벨 장인의 킬 모음집</sub>
    </td>
  </tr>
</table>

<sub>썸네일을 누르면 YouTube 로 이동한다. 영상의 저작권은 각 제작자에게 있다.</sub>

## 구현된 기술

| 기술 | 상태 | 기술 | 상태 |
|---|:-:|---|:-:|
| 슬라이드 | ✅ | 월 바운스 (벽점프) | ✅ |
| 슬라이드 점프 | ✅ | 탭 스트레이프 | ✅ |
| 점프 슬라이드 | ✅ | 집라인 점프 / 수직 집라인 | ✅ |
| 에어 스트레이프 | ✅ | 집라인 슈퍼 점프 | ✅ |
| 버니합 | ✅ | 슈퍼글라이드 | ➖ (파쿠르, 제외) |

> **파쿠르 관련 동작은 일부러 넣지 않았다.** 맨틀(턱 잡고 오르기), 벽 타기 같은 파쿠르 계열은 이 프로젝트의 범위에서 뺐다. 그래서 맨틀이 있어야 하는 슈퍼글라이드도 구현하지 않는다.

- 기술 성공 판정과 입력 키 표시 (누른 키, 순서, 간격)
- 기술별 가이드맵과 초급 / 중급 / 상급 코스
- 키 순서와 타이밍을 보여 주는 커맨드 트레이너 (Unreal)
- Apex 와 같은 공식의 마우스 감도, 물리 틱 속도 선택 (60 ~ 240Hz)

## 바로가기

<table>
  <tr>
    <td align="center" width="50%">
      <h3><a href="Docs/moves.md">📖 무빙 설명</a></h3>
      기술별 원리, 입력 순서, 연습 방법
    </td>
    <td align="center" width="50%">
      <h3><a href="Docs/download.md">⬇️ 다운로드 · 코드</a></h3>
      실행 파일, 빌드 방법, 폴더 구조
    </td>
  </tr>
</table>
