# ScopeCheck

**C++ 코드의 수정 전후 폴더를 비교해 허용한 파일이나 함수 본문 밖에서 발생한 변경을 찾는 명령줄 도구입니다.**

AI에게 `add` 함수만 고쳐 달라고 요청해도 같은 파일의 `subtract` 함수까지 바뀔 수 있습니다. 파일 이름만 확인하면 두 경우를 구분하기 어렵습니다. ScopeCheck는 `calculator.cpp#add`처럼 허용 범위를 정해 두고, 실제 변경이 그 범위를 지켰는지 검사합니다.

| [수정 전 코드](examples/before/calculator.cpp)와 비교할 대상 | `add`의 계산식 | `subtract`의 계산식 | 판정 |
| --- | --- | --- | --- |
| [두 함수가 바뀐 코드](examples/after/calculator.cpp) | `a + b`로 수정 | `a * b`로 변경 | `OUT_OF_SCOPE` · 종료 코드 1 |
| [범위 밖 변경을 되돌린 코드](examples/corrected/calculator.cpp) | `a + b`로 수정 | 원래 식 `a - b` 유지 | `IN_SCOPE` · 종료 코드 0 |

## 빠른 시작

Git과 C++20 컴파일러가 필요합니다. 검사와 보고서 생성에는 C++ 표준 라이브러리만 사용합니다. Python은 자동 테스트를 실행할 때만 필요합니다. 저장소를 복제한 뒤 아래 명령은 모두 **저장소 최상위 폴더**에서 실행합니다.

```sh
git clone https://github.com/kyledh1127/ScopeCheck.git
cd ScopeCheck
```

### Windows · Visual Studio 2022

1. Visual Studio Installer에서 **C++를 사용한 데스크톱 개발**, **MSVC v143** 및 **Windows SDK**를 설치합니다.
2. Visual Studio에서 [ScopeCheck.slnx](ScopeCheck.slnx)를 엽니다. 솔루션 형식을 열 수 없다면 [ScopeCheck.vcxproj](ScopeCheck/ScopeCheck.vcxproj)를 직접 엽니다.
3. 상단에서 **Debug**와 **x64**를 선택하고 **빌드 → 솔루션 빌드**(`Ctrl+Shift+B`)를 실행합니다.
4. **명령 프롬프트(cmd.exe)** 에서 아래 두 검사를 순서대로 실행합니다. 빌드 출력에 다른 경로가 표시되면 실행 파일 경로만 바꿉니다.

```bat
x64\Debug\ScopeCheck.exe examples\before examples\after examples\allowed.txt
echo %ERRORLEVEL%
x64\Debug\ScopeCheck.exe examples\before examples\corrected examples\allowed.txt
echo %ERRORLEVEL%
```

### Linux · g++

```sh
g++ -std=c++20 -Wall -Wextra -Wpedantic ScopeCheck/ScopeCheck.cpp -o scopecheck
./scopecheck examples/before examples/after examples/allowed.txt
echo $?
./scopecheck examples/before examples/corrected examples/allowed.txt
echo $?
```

### 예상 결과

첫 번째 예제에는 의도적으로 범위 밖 변경을 넣었습니다. **첫 번째 검사에서 1, 두 번째 검사에서 0**이 나오면 두 상황을 올바르게 구분한 것입니다.

```text
MODIFIED    OUT_OF_SCOPE    calculator.cpp    change outside authorized function bodies
1
MODIFIED    IN_SCOPE        calculator.cpp    add (after line 2)
0
```

`after line 2`는 수정 후 파일에서 `add` 본문의 여는 중괄호가 있는 줄을 뜻합니다.

## 내 프로젝트에 적용하기

1. 수정 전 폴더를 별도로 보관하고 복사본에서 코드를 수정합니다. 두 폴더 안의 상대 경로를 동일하게 유지합니다.
2. [허용 목록 예제](examples/allowed.txt)를 참고해 UTF-8 텍스트 파일에 한 줄당 한 규칙을 적습니다.
3. 아래 순서로 경로를 전달합니다. 공백이 포함된 경로는 큰따옴표로 감쌉니다.

```text
ScopeCheck <수정 전 폴더> <수정 후 폴더> <허용 목록 파일> [--review <요청 파일>]
```

| 허용 목록에 적을 내용 | 허용하는 변경 |
| --- | --- |
| `include/settings.h` | 해당 파일 전체의 추가, 수정, 삭제 |
| `src/calculator.cpp#add` | 해당 파일에 이미 있는 `add` 함수의 본문 수정 |
| 빈 목록 | 어떤 변경도 허용하지 않음 |

경로는 각 비교 폴더를 기준으로 적습니다. 파일과 함수 이름은 대소문자를 구분합니다. 같은 파일에서 여러 함수를 허용하려면 함수마다 한 줄씩 적습니다. 같은 파일에 전체 허용 규칙과 함수 규칙을 함께 쓰면 입력 오류가 발생합니다. 절대 경로와 상위 폴더를 가리키는 `..`는 사용할 수 없습니다.

### 결과 해석

[ScopeCheck.cpp](ScopeCheck/ScopeCheck.cpp)는 하위 폴더를 포함해 소문자 확장자 `.cpp`, `.h` 파일을 찾습니다. 상대 경로와 내용을 비교해 `ADDED`, `MODIFIED`, `DELETED`를 구분합니다. 파일 이름을 바꾸면 삭제와 추가로 표시합니다.

| 종료 코드 | 결과 | 확인할 내용 |
| --- | --- | --- |
| 0 | `NO_CHANGES` 또는 모든 변경이 `IN_SCOPE` | 검사 대상에 차이가 없거나 모든 변경이 허용 범위 안에 있습니다. |
| 1 | `OUT_OF_SCOPE` | 허용되지 않은 파일 또는 함수 본문 밖의 차이를 검토합니다. |
| 2 | `ERROR` | 인수 개수, 입력 경로, 읽기 권한과 허용 목록 형식을 확인합니다. |
| 3 | `UNANALYZED` | 함수가 없거나 중복되는지, 지원하지 않는 문법이 있는지 확인합니다. |

여러 파일에서 범위 위반과 분석 불가가 함께 발생하면 종료 코드는 3입니다. 파일별 판정은 출력에 각각 남습니다.

## Agent에게 검토 요청하기

`--review` 옵션은 [원래 요청](examples/request.txt)과 검사 결과를 Markdown으로 출력합니다. 아래 명령은 이를 `review.md`에 저장합니다. 같은 이름의 파일이 있으면 덮어씁니다.

**Windows 명령 프롬프트**

```bat
x64\Debug\ScopeCheck.exe examples\before examples\after examples\allowed.txt --review examples\request.txt > review.md
echo %ERRORLEVEL%
type review.md
```

**Linux**

```sh
./scopecheck examples/before examples/after examples/allowed.txt --review examples/request.txt > review.md
echo $?
cat review.md
```

아래는 같은 입력을 사용한 Windows 실행 화면입니다. 화면에서는 예제 폴더에서 실행하고 `%SC_EXE%`에 실행 파일 경로를 지정했습니다. 보고서를 저장해도 범위 위반을 알리는 종료 코드 1이 유지됩니다.

![add 함수만 수정하라는 요청과 calculator.cpp의 OUT_OF_SCOPE 판정이 담긴 검토 문서](docs/review-result.webp)

1. 사용자가 [AGENTS.md](AGENTS.md), 생성한 `review.md`, 공유해도 되는 수정 전후 코드 조각을 Agent에게 전달합니다. 보고서에는 요청과 경로가 포함되므로 공유 전에 민감한 정보가 있는지 확인합니다.
2. Agent는 제공된 근거로 범위 밖 변경이 요청과 관련되는지 설명합니다. 자료가 부족하면 추가로 확인할 내용을 제시합니다.
3. 사용자가 변경을 수용하거나 수정할지 결정하고 같은 조건에서 다시 검사합니다.

[실제 검토 기록](docs/agent-review-example.md)에는 `subtract`의 곱셈 변경을 되돌리라는 권고가 있습니다. 위의 두 번째 예제로 권고를 반영한 결과를 재현할 수 있습니다. 프로그램은 모델 API를 호출하거나 코드를 자동으로 전송하지 않으며 API 키가 필요 없습니다.

## 자동 테스트

Python 3.8 이상과 표준 라이브러리를 사용합니다. 운영체제에 맞는 명령 하나를 실행합니다.

```bat
python tests\test_scopecheck.py x64\Debug\ScopeCheck.exe
```

```sh
python3 tests/test_scopecheck.py ./scopecheck
```

[테스트 스크립트](tests/test_scopecheck.py)는 임시 폴더와 저장소 예제를 사용해 출력과 종료 코드를 검사합니다. 파일 추가·삭제, 허용한 함수 안팎의 변경, 잘못된 경로, 분석 불가, 보고서 생성 등을 확인합니다.

Windows에서 18개가 통과했고 파일 읽기 권한 검사 1개는 제외됐습니다. 이 검사는 POSIX 환경의 일반 사용자로 실행할 때 적용됩니다. Linux에서 일반 사용자로 실행한 결과는 19개 통과입니다.

![Windows 자동 테스트 실행 결과. 18개 통과, POSIX 권한 검사 1개 제외](docs/test-result.webp)

## 함수 검사 방식과 한계

[FunctionScope.h](ScopeCheck/FunctionScope.h)는 주석과 문자열 속 중괄호를 건너뛰고 함수 본문의 경계를 찾습니다. 두 버전에서 허용한 본문을 제외한 나머지 부분을 바이트 단위로 비교합니다. 함수 이름, 매개변수, 본문 밖의 공백이나 줄바꿈도 판정에 영향을 줍니다.

- 함수 규칙은 파일 최상위에 정의한 이름이 유일한 단순 함수에 적합합니다. 반환형과 매개변수는 `int`, `double` 등 제한된 기본형을 지원합니다.
- 클래스·네임스페이스 블록, 템플릿, 오버로드, 매크로 등은 지원 범위 밖입니다. 분석할 수 없는 구조를 감지하면 `UNANALYZED`로 표시합니다.
- 함수 분석은 파일당 최대 1 MiB, 검토 요청은 최대 16 KiB입니다.
- `IN_SCOPE`는 변경 위치에 대한 판정입니다. 수정한 함수가 올바른 값을 반환하는지는 별도의 빌드와 동작 테스트로 확인해야 합니다.
