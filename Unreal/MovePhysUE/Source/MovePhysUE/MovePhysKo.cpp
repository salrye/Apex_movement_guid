#include "MovePhysKo.h"

namespace
{
	struct FPair
	{
		const TCHAR* En;
		const TCHAR* Ko;
	};

	// 영어 원문 → 한국어. 원문은 Engine/game/moves.cpp, trainer.cpp, map.cpp 와 글자 하나까지 같아야 한다
	const FPair GPairs[] = {
		// ---- 무빙 이름 ----
		{TEXT("Slide"), TEXT("슬라이드")},
		{TEXT("Slide Jump"), TEXT("슬라이드 점프")},
		{TEXT("Jump Slide"), TEXT("점프 슬라이드")},
		{TEXT("Air Strafe"), TEXT("에어 스트레이프")},
		{TEXT("Bunny Hop"), TEXT("버니합")},
		{TEXT("Wall Bounce"), TEXT("월 바운스")},
		{TEXT("Zipline Jump"), TEXT("집라인 점프")},
		{TEXT("Vertical Zipline"), TEXT("수직 집라인")},
		{TEXT("Zipline Superjump"), TEXT("집라인 슈퍼 점프")},
		{TEXT("Tap Strafe"), TEXT("탭 스트레이프")},
		{TEXT("Superglide"), TEXT("슈퍼글라이드")},
		{TEXT("Wall Jump (no slide)"), TEXT("벽 점프 (슬라이드 없이)")},
		{TEXT("180 Wall Jump"), TEXT("180도 벽 점프")},
		{TEXT("Side Tap (90)"), TEXT("옆 탭스 (90도)")},
		{TEXT("180 Tap Strafe"), TEXT("180도 탭스")},
		{TEXT("Chain Tap (L > R)"), TEXT("연속 탭스 (왼쪽 → 오른쪽)")},

		// ---- 구역 이름 (스폰) ----
		{TEXT("Course: Beginner"), TEXT("코스: 초급")},
		{TEXT("Course: Intermediate"), TEXT("코스: 중급")},
		{TEXT("Course: Advanced"), TEXT("코스: 상급")},
		{TEXT("Straight track"), TEXT("직선 주로")},
		{TEXT("Stairs"), TEXT("계단")},
		{TEXT("Ledges 40/56/70/90"), TEXT("턱 40/56/70/90")},
		{TEXT("Slide tunnel"), TEXT("슬라이드 터널")},
		{TEXT("Thin wall"), TEXT("얇은 벽")},
		{TEXT("Pillars"), TEXT("기둥")},
		{TEXT("Ramps 20/30/40/50 deg"), TEXT("경사로 20/30/40/50도")},

		// ---- 난이도, 판정 등급, 상황 표시 ----
		{TEXT("BEGINNER"), TEXT("초급")},
		{TEXT("INTERMEDIATE"), TEXT("중급")},
		{TEXT("ADVANCED"), TEXT("상급")},
		{TEXT("PERFECT"), TEXT("퍼펙트")},
		{TEXT("GOOD"), TEXT("좋음")},
		{TEXT("EARLY"), TEXT("빠름")},
		{TEXT("LATE"), TEXT("늦음")},
		{TEXT("MISS"), TEXT("놓침")},
		{TEXT("LAND"), TEXT("착지")},
		{TEXT("SLIDE"), TEXT("슬라이드")},
		{TEXT("WALL"), TEXT("벽")},

		// ---- 가이드맵 안내 (moves.cpp) ----
		{TEXT("Shift (once) = sprint ON, hold W"), TEXT("Shift 한 번 = 달리기 켜기, W 누르고 있기")},
		{TEXT("Reach 250+ u/s (sprint = 300)"), TEXT("250 u/s 이상까지 가속 (달리기 = 300)")},
		{TEXT("Hold Ctrl -> slide (+boost if ready)"), TEXT("Ctrl 누르고 있기 → 슬라이드 (준비됐으면 부스트)")},
		{TEXT("Release Ctrl to stand up"), TEXT("Ctrl 을 떼면 일어선다")},
		{TEXT("Boost has a 2s cooldown. Slide ends below 120 u/s."), TEXT("부스트는 2초마다 한 번. 120 u/s 아래로 떨어지면 슬라이드가 끝난다.")},
		{TEXT("Sprint (Shift once) + W"), TEXT("달리기 (Shift 한 번) + W")},
		{TEXT("Hold Ctrl -> slide"), TEXT("Ctrl 누르고 있기 → 슬라이드")},
		{TEXT("Space / Wheel down while sliding"), TEXT("슬라이드 중에 Space / 휠 다운")},
		{TEXT("Keep the slide speed in the air"), TEXT("슬라이드 속도를 공중에서도 유지")},
		{TEXT("Jump early in the slide, before friction eats the boost."), TEXT("마찰로 부스트가 줄기 전에, 슬라이드 초반에 점프.")},
		{TEXT("Space / Wheel down -> jump"), TEXT("Space / 휠 다운 → 점프")},
		{TEXT("Hold Ctrl BEFORE landing"), TEXT("착지 전에 Ctrl 누르고 있기")},
		{TEXT("Land at 250+ u/s -> slide starts"), TEXT("250 u/s 이상으로 착지 → 슬라이드 시작")},
		{TEXT("Crouching in the air also pulls your legs up."), TEXT("공중에서 웅크리면 다리도 당겨 올린다.")},
		{TEXT("Jump (Space / Wheel down)"), TEXT("점프 (Space / 휠 다운)")},
		{TEXT("Release W"), TEXT("W 떼기")},
		{TEXT("Hold A (or D)"), TEXT("A (또는 D) 누르고 있기")},
		{TEXT("Turn mouse smoothly the same way"), TEXT("같은 방향으로 마우스를 부드럽게 돌리기")},
		{TEXT("Turn too fast = speed loss. Gain shows on landing."), TEXT("너무 빨리 돌리면 속도가 준다. 늘어난 속도는 착지할 때 표시.")},
		{TEXT("Sprint + Ctrl: slide"), TEXT("달리다가 Ctrl: 슬라이드")},
		{TEXT("Wheel down early in the slide (slide jump)"), TEXT("슬라이드 초반에 휠 다운 (슬라이드 점프)")},
		{TEXT("Keep Ctrl held in the air"), TEXT("공중에서도 Ctrl 계속 누르기")},
		{TEXT("Spam Wheel down as you land = slide hop"), TEXT("착지할 때 휠 다운 연타 = 슬라이딩 버니합")},
		{TEXT("Landing crouched slides again. A jump up to 0.1s before landing still counts."), TEXT("웅크린 채 착지하면 다시 슬라이드. 착지 0.1초 전까지 누른 점프도 인정된다.")},
		{TEXT("Run at a wall, slide jump (Wheel down)"), TEXT("벽을 향해 달려 슬라이드 점프 (휠 다운)")},
		{TEXT("Touch the wall in the air ('wall' shows)"), TEXT("공중에서 벽에 닿기 ('wall' 표시)")},
		{TEXT("Wheel down as you touch it (0.12s grace)"), TEXT("벽에 닿는 순간 휠 다운 (0.12초 여유)")},
		{TEXT("Release W, steer with A/D + mouse"), TEXT("W 떼고 A/D + 마우스로 방향 조절")},
		{TEXT("Up to 3 per airtime. Speed along the wall is kept."), TEXT("한 번 뜬 동안 3번까지. 벽을 따라가던 속도는 유지.")},
		{TEXT("Jump under the rope, hold E to grab"), TEXT("줄 아래에서 점프, E 를 눌러 잡기")},
		{TEXT("Look the way you want to ride"), TEXT("타고 갈 방향을 바라보기")},
		{TEXT("Ride to the red strip (450 u/s)"), TEXT("빨간 띠까지 타고 가기 (450 u/s)")},
		{TEXT("Space / Wheel down: jump off with rope speed"), TEXT("Space / 휠 다운: 줄 속도 그대로 뛰어내리기")},
		{TEXT("Ctrl drops off. Rope speed carries into the jump -> slide / bhop."), TEXT("Ctrl 은 그냥 떨어지기. 줄 속도가 점프로 이어진다 → 슬라이드 / 버니합.")},
		{TEXT("Walk to the vertical rope, hold E"), TEXT("수직 줄까지 걸어가 E 누르기")},
		{TEXT("Ride up (550 u/s)"), TEXT("위로 올라가기 (550 u/s)")},
		{TEXT("Look at the ledge while riding"), TEXT("올라가는 동안 턱 쪽을 바라보기")},
		{TEXT("At the top you are pushed onto the ledge"), TEXT("꼭대기에서 턱 위로 밀려 올라간다")},
		{TEXT("Space mid-rope jumps off toward where you look."), TEXT("줄 중간에 Space 를 누르면 바라보는 쪽으로 뛰어내린다.")},
		{TEXT("Run, jump at the red strip"), TEXT("달려서 빨간 띠에서 점프")},
		{TEXT("Hold E -> grab the rope"), TEXT("E 누르기 → 줄 잡기")},
		{TEXT("Space / Wheel down within 0.1s"), TEXT("0.1초 안에 Space / 휠 다운")},
		{TEXT("Look at the platform while jumping"), TEXT("점프하면서 발판 쪽을 바라보기")},
		{TEXT("Wheel down makes the timing easy. Grab->jump ms shows on screen."), TEXT("휠 다운이면 타이밍이 쉽다. 잡기→점프 시간(ms)이 화면에 나온다.")},
		{TEXT("Slide jump"), TEXT("슬라이드 점프")},
		{TEXT("In air: release W, hold A (or D)"), TEXT("공중에서: W 떼고 A (또는 D) 누르고 있기")},
		{TEXT("Turn mouse the same way"), TEXT("같은 방향으로 마우스 돌리기")},
		{TEXT("Spam Wheel up: each tap turns you up to 20 deg"), TEXT("휠 업 연타: 한 번에 최대 20도씩 꺾인다")},
		{TEXT("Holding W does nothing: only NEW forward presses turn you. 40+ deg in one airtime = success."), TEXT("W 를 누르고만 있으면 소용없다: 새로 누른 전진 입력만 꺾는다. 한 번 뜬 동안 40도 이상 = 성공.")},
		{TEXT("Mantle onto a ledge"), TEXT("턱에 매달려 오르기 (맨틀)")},
		{TEXT("At the top: Space + Ctrl together"), TEXT("꼭대기에서: Space + Ctrl 동시에")},
		{TEXT("Check the forward speed burst"), TEXT("앞으로 튀어 나가는 속도 확인")},
		{TEXT("NOT in the engine yet: needs mantle first."), TEXT("아직 엔진에 없음: 맨틀이 먼저 필요.")},

		// ---- 트레이너 커맨드 힌트·팁 (trainer.cpp) ----
		{TEXT("hold W, tap Shift (sprint)"), TEXT("W 누른 채 Shift 한 번 (달리기)")},
		{TEXT("at 250+ u/s: hold Ctrl (slide)"), TEXT("250 u/s 이상에서 Ctrl 누르고 있기 (슬라이드)")},
		{TEXT("Ctrl before 250 u/s = crouch walk, no slide."), TEXT("250 u/s 전에 Ctrl = 웅크려 걷기, 슬라이드 아님.")},
		{TEXT("jump early in the slide"), TEXT("슬라이드 초반에 점프")},
		{TEXT("Space before the slide starts = plain jump. Wheel down also jumps."), TEXT("슬라이드 시작 전에 Space = 그냥 점프. 휠 다운으로도 점프된다.")},
		{TEXT("jump at 250+ u/s"), TEXT("250 u/s 이상에서 점프")},
		{TEXT("walk to the rope (hold W)"), TEXT("줄 아래까지 걷기 (W 누르고 있기)")},
		{TEXT("at the rope: hold E (grab, ride up, look at the ledge)"), TEXT("줄에서 E 누르고 있기 (잡고 올라가며 턱 쪽 보기)")},
		{TEXT("Keep looking at the ledge: at the top you are pushed onto it. Space mid-rope jumps off."), TEXT("턱 쪽을 계속 보고 있으면 꼭대기에서 턱 위로 내려진다. 올라가는 중 Space = 뛰어내림.")},
		{TEXT("jump at the red strip"), TEXT("빨간 띠에서 점프")},
		{TEXT("hold E: grab the rope"), TEXT("E 누르고 있기: 줄 잡기")},
		{TEXT("jump right after the grab (within 0.1s)"), TEXT("잡자마자 점프 (0.1초 안)")},
		{TEXT("Wheel down makes the timing easy. Look at the platform while you jump."), TEXT("휠 다운으로 점프하면 타이밍이 쉽다. 점프할 때 발판 쪽을 보기.")},
		{TEXT("GRAB"), TEXT("잡기")},
		{TEXT("TOP"), TEXT("꼭대기")},
		{TEXT("hold Ctrl before landing"), TEXT("착지 전에 Ctrl 누르고 있기")},
		{TEXT("Ctrl can go down any time in the air, but it must be down when you land."), TEXT("Ctrl 은 공중 어느 때 눌러도 되지만, 착지할 때 눌려 있어야 한다.")},
		{TEXT("jump"), TEXT("점프")},
		{TEXT("release W, hold A or D, turn the mouse the same way"), TEXT("W 떼고 A 또는 D 누르고 있기, 같은 방향으로 마우스 돌리기")},
		{TEXT("Turn the mouse smoothly toward the A/D side. Turning too fast loses speed."), TEXT("A/D 쪽으로 마우스를 부드럽게 돌리기. 너무 빨리 돌리면 속도가 준다.")},
		{TEXT("slide jump with Wheel down"), TEXT("휠 다운으로 슬라이드 점프")},
		{TEXT("keep Ctrl, Wheel down on landing"), TEXT("Ctrl 유지, 착지하는 순간 휠 다운")},
		{TEXT("Keep Ctrl held the whole time. A jump up to 0.1s before landing is buffered: spam Wheel down near the ground."), TEXT("Ctrl 은 끝까지 누르고 있기. 착지 0.1초 전까지 누른 점프는 저장된다: 땅 근처에서 휠 다운 연타.")},
		{TEXT("slide jump at the wall"), TEXT("벽을 향해 슬라이드 점프")},
		{TEXT("jump as you touch the wall"), TEXT("벽에 닿는 순간 점프")},
		{TEXT("release W, steer: A or D + mouse the same way"), TEXT("W 떼고 방향 조절: A 또는 D + 같은 방향 마우스")},
		{TEXT("Up to 3 wall jumps per airtime. Speed along the wall is kept."), TEXT("한 번 뜬 동안 벽 점프 3번까지. 벽을 따라가던 속도는 유지.")},
		{TEXT("slide jump"), TEXT("슬라이드 점프")},
		{TEXT("in the air: release W, hold A or D, turn the mouse the same way"), TEXT("공중에서: W 떼고 A 또는 D 누르고 있기, 같은 방향으로 마우스 돌리기")},
		{TEXT("Holding W does nothing: only NEW forward presses (Wheel up) turn you. Mouse and A/D the same way."),
		 TEXT("W 를 누르고만 있으면 소용없다: 새로 누른 전진 입력(휠 업)만 꺾는다. 마우스와 A/D 는 같은 방향.")},
		{TEXT("spam Wheel up"), TEXT("휠 업 연타")},
		{TEXT("run at the wall at an angle, jump"), TEXT("벽을 비스듬히 향해 달리다 점프")},
		{TEXT("jump again as you touch the wall"), TEXT("벽에 닿는 순간 다시 점프")},
		{TEXT("tuck (Ctrl) to clear the ledge"), TEXT("턱을 넘도록 웅크리기 (Ctrl)")},
		{TEXT("No slide needed. The wall jump goes up (+52u) and away from the wall."), TEXT("슬라이드 필요 없음. 벽 점프는 위로(+52u), 벽 반대쪽으로 튄다.")},
		{TEXT("jump at the wall"), TEXT("벽을 향해 점프")},
		{TEXT("turn the mouse around (180)"), TEXT("마우스로 뒤돌기 (180도)")},
		{TEXT("W: run on the way you came"), TEXT("W: 온 길로 계속 달리기")},
		{TEXT("Finish the turn before the wall jump, so you already face where you are going."), TEXT("벽 점프 전에 돌기를 끝내서, 갈 방향을 미리 보고 있기.")},
		{TEXT("release W, hold D, turn mouse right"), TEXT("W 떼고 D 누르고 있기, 마우스 오른쪽으로")},
		{TEXT("Each Wheel up turns up to 20 degrees: 5 taps for a corner. Keep turning the mouse with it."), TEXT("휠 업 한 번에 최대 20도: 모퉁이 하나에 5번. 마우스도 계속 같이 돌리기.")},
		{TEXT("release W, hold A or D, turn the mouse all the way around"), TEXT("W 떼고 A 또는 D 누르고 있기, 마우스로 완전히 뒤돌기")},
		{TEXT("9 taps in one jump: roll the wheel fast (18+ per second) while the mouse turns 180."),
		 TEXT("한 번 점프에 9번: 마우스로 180도 도는 동안 휠을 빠르게 (초당 18번 이상).")},
		{TEXT("release W, hold A, turn mouse left"), TEXT("W 떼고 A 누르고 있기, 마우스 왼쪽으로")},
		{TEXT("Switch A to D and mouse left to right in one move, then keep rolling the wheel."), TEXT("A → D, 마우스 왼쪽 → 오른쪽을 한 번에 바꾸고, 휠은 계속 굴리기.")},
		{TEXT("switch: release A, hold D, mouse right"), TEXT("전환: A 떼고 D 누르고 있기, 마우스 오른쪽")},
	};

	const TMap<FString, FString>& Table()
	{
		static const TMap<FString, FString> Map = []
		{
			TMap<FString, FString> M;
			for (const FPair& P : GPairs)
			{
				M.Add(P.En, P.Ko);
			}
			return M;
		}();
		return Map;
	}

	FString FromUtf8(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
}

namespace MovePhysKo
{
	FString Text(const char* En)
	{
		if (!En)
		{
			return FString();
		}
		const FString Src(UTF8_TO_TCHAR(En));
		if (const FString* Found = Table().Find(Src))
		{
			return *Found;
		}
		// 가이드맵 스폰 이름 "Guide: Slide" → "가이드: 슬라이드"
		static const FString GuidePrefix(TEXT("Guide: "));
		if (Src.StartsWith(GuidePrefix))
		{
			const FString Name = Src.Mid(GuidePrefix.Len());
			const FString* Ko = Table().Find(Name);
			return FString(TEXT("가이드: ")) + (Ko ? *Ko : Name);
		}
		return Src;
	}

	FString Keys(const std::string& En)
	{
		// "release X" 를 "X 떼기" 로. X 는 다음 " +", " >", "," 또는 끝까지
		const FString Src = FromUtf8(En);
		static const FString Release(TEXT("release "));
		FString Out;
		int32 i = 0;
		while (i < Src.Len())
		{
			const int32 At = Src.Find(Release, ESearchCase::CaseSensitive, ESearchDir::FromStart, i);
			if (At == INDEX_NONE)
			{
				Out += Src.Mid(i);
				break;
			}
			Out += Src.Mid(i, At - i);
			int32 End = At + Release.Len();
			while (End < Src.Len() && !(Src[End] == TEXT(' ') && End + 1 < Src.Len() && (Src[End + 1] == TEXT('+') || Src[End + 1] == TEXT('>') || Src[End + 1] == TEXT(' '))) &&
			       Src[End] != TEXT(','))
			{
				++End;
			}
			Out += Src.Mid(At + Release.Len(), End - At - Release.Len()) + TEXT(" 떼기");
			i = End;
		}
		return Out;
	}

	FString FailReason(const std::string& En)
	{
		const FString Src = FromUtf8(En);
		FString Left;
		FString Right;
		// "released X too early - keep it down until STEP"
		if (Src.StartsWith(TEXT("released ")) && Src.Split(TEXT(" too early - keep it down until "), &Left, &Right))
		{
			return FString::Printf(TEXT("%s 를 너무 일찍 뗌 - [%s] 칸까지 누르고 있기"), *Left.Mid(9), *Keys(TCHAR_TO_UTF8(*Right)));
		}
		// "expected STEP, got X"
		if (Src.StartsWith(TEXT("expected ")) && Src.Split(TEXT(", got "), &Left, &Right))
		{
			return FString::Printf(TEXT("[%s] 차례인데 %s 를 누름"), *Keys(TCHAR_TO_UTF8(*Left.Mid(9))), *Right);
		}
		// "stopped at step N: STEP"
		if (Src.StartsWith(TEXT("stopped at step ")) && Src.Split(TEXT(": "), &Left, &Right))
		{
			return FString::Printf(TEXT("%s번째 칸에서 멈춤: [%s]"), *Left.Mid(16), *Keys(TCHAR_TO_UTF8(*Right)));
		}
		// 좌우 고정: "... you chose left (A + Mouse L), ..."
		auto SideKo = [](const FString& S) { return S.Contains(TEXT("left")) ? FString(TEXT("왼쪽 (A + Mouse L)")) : FString(TEXT("오른쪽 (D + Mouse R)")); };
		// "turned the mouse the other way - you chose SIDE, turn the same way"
		if (Src.StartsWith(TEXT("turned the mouse the other way")))
		{
			return FString::Printf(TEXT("마우스를 반대로 돌림 - %s 을 골랐어요, 같은 쪽으로 돌리기"), *SideKo(Src));
		}
		// "X is the other side - you chose SIDE, keep the same side"
		if (Src.Split(TEXT(" is the other side - "), &Left, &Right))
		{
			return FString::Printf(TEXT("%s 는 반대쪽 - %s 을 골랐어요, 같은 쪽으로"), *Left, *SideKo(Right));
		}
		// "X before Y - press STEP in this order (together is OK)"
		FString Pressed;
		FString Expected;
		if (Src.Split(TEXT(" - press "), &Left, &Right) && Left.Split(TEXT(" before "), &Pressed, &Expected))
		{
			Right.RemoveFromEnd(TEXT(" in this order (together is OK)"));
			return FString::Printf(TEXT("%s 보다 %s 를 먼저 누름 - [%s] 순서대로 (동시는 괜찮음)"), *Expected, *Pressed, *Keys(TCHAR_TO_UTF8(*Right)));
		}
		return Src;
	}

	FString Event(const std::string& En)
	{
		static const FPair Prefixes[] = {
			{TEXT("ZIPLINE SUPERJUMP"), TEXT("집라인 슈퍼 점프")},
			{TEXT("VERTICAL ZIPLINE  top"), TEXT("수직 집라인  꼭대기")},
			{TEXT("ZIPLINE JUMP"), TEXT("집라인 점프")},
			{TEXT("JUMP SLIDE"), TEXT("점프 슬라이드")},
			{TEXT("SLIDE JUMP"), TEXT("슬라이드 점프")},
			{TEXT("SLIDE"), TEXT("슬라이드")},
			{TEXT("BHOP"), TEXT("버니합")},
			{TEXT("WALL BOUNCE"), TEXT("월 바운스")},
			{TEXT("TAP STRAFE"), TEXT("탭 스트레이프")},
			{TEXT("AIR STRAFE"), TEXT("에어 스트레이프")},
		};
		FString Out = FromUtf8(En);
		for (const FPair& P : Prefixes)
		{
			if (Out.StartsWith(P.En, ESearchCase::CaseSensitive))
			{
				Out = FString(P.Ko) + Out.Mid(FCString::Strlen(P.En));
				break;
			}
		}
		Out.ReplaceInline(TEXT("grab->jump"), TEXT("잡기→점프"), ESearchCase::CaseSensitive);
		Out.ReplaceInline(TEXT(" - TOO LATE"), TEXT(" - 늦음"), ESearchCase::CaseSensitive);
		Out.ReplaceInline(TEXT("+boost"), TEXT("+부스트"), ESearchCase::CaseSensitive);
		Out.ReplaceInline(TEXT(" deg left"), TEXT("도 왼쪽"), ESearchCase::CaseSensitive);
		Out.ReplaceInline(TEXT(" deg right"), TEXT("도 오른쪽"), ESearchCase::CaseSensitive);
		return Out;
	}
}
