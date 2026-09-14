# 코드 컨벤션

프로젝트에서 직접 작성한 C++·GLSL은 루트 `.clang-format`을 기준으로 한다.
Visual Studio에 포함된 clang-format 19.1.5로 적용했다.

- 중괄호는 다음 줄에 놓는 Allman 스타일을 사용한다.
- 짧은 함수·람다도 본문을 여러 줄로 펼친다.
- 조건문·반복문은 한 문장이어도 중괄호와 줄바꿈을 사용한다.
- 실행문은 한 줄에 하나씩 쓴다. `for` 헤더는 예외다.
- 들여쓰기는 탭 대신 공백 4칸, 함수 정의 사이는 빈 줄 하나로 구분한다.
- 긴 표현식·인자 목록은 120열을 기준으로 나눈다. 문자열·주석 내용은 바꾸지 않는다.
- `#include` 순서는 유지한다. 특히 C++의 `stdafx.h`를 첫 번째로 유지한다.
- 좌표·색상 등 짧은 초기화 목록과 연관된 변수 선언은 한 줄로 둘 수 있다.
- PowerShell도 블록 중괄호를 다음 줄에 두고 공백 4칸으로 들여쓴다.

예시:

```cpp
if (player.hp <= 0)
{
    player.hp = 0;
    Die();
    return;
}
```

## 적용 및 확인

저장소 루트의 PowerShell에서 실행한다. 설치 위치가 다르면 포매터 경로만 바꾼다.
외부 라이브러리인 `SimpleGame/Dependencies`는 대상에서 제외한다.
프로젝트 설정 XML, 생성 이미지, 빌드 산출물은 코드 포매팅 대상이 아니다.

```powershell
$formatterPath = 'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\Llvm\x64\bin\clang-format.exe'
$formatFiles = @(rg --files SimpleGame -g '*.cpp' -g '*.h' -g '*.vs' -g '*.fs' -g '!**/Dependencies/**')

# C++와 GLSL 서식 적용. 게임을 빌드하거나 실행하지 않는다.
& $formatterPath --style=file --fallback-style=none --assume-filename=source.cpp -i @formatFiles

# 파일을 변경하지 않고 서식만 확인한다.
& $formatterPath --style=file --fallback-style=none --assume-filename=source.cpp --dry-run --Werror @formatFiles
```

포매터의 `InsertBraces`가 단일 조건문·반복문에 중괄호를 추가하므로 적용 후 diff도 확인한다.
외부 라이브러리까지 포함하는 전체 폴더 재귀 포매팅은 하지 않는다.
