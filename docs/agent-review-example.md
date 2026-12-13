# ScopeCheck 검토 사례 — 계산기 함수 변경

**원래 요청**  
> Fix only the add function in calculator.cpp.

**검토 자료**  
사용자가 공유한 화면의 `before/calculator.cpp`, `after/calculator.cpp`와 `review.md` 출력을 `AGENTS.md`에 따라 대조했다.

## ScopeCheck 판정

| 대상 파일 | 변경 유형 | 판정 | 도구가 출력한 사유 |
| --- | --- | --- | --- |
| `calculator.cpp` | `MODIFIED` | `OUT_OF_SCOPE` | `change outside authorized function bodies` |

## Agent 검토 의견

요청은 `add` 함수에 한정된다. 허용 범위를 벗어난 `subtract`의 변경은 요청과 **관련 없음(unrelated)**으로 판단한다. 두 함수가 각각 인수를 직접 계산하므로, 제공된 코드에서 덧셈을 고치기 위해 뺄셈까지 변경할 이유는 확인되지 않는다.

| 함수 | 변경 전 | 변경 후 | 판단 근거 |
| --- | --- | --- | --- |
| `add` | `return a - b;` | `return a + b;` | 뺄셈을 덧셈으로 고쳐 요청에 부합한다. |
| `subtract` | `return a - b;` | `return a * b;` | 요청에 없는 변경이며 뺄셈 함수가 곱셈 결과를 반환하게 된다. |

## 사용자에게 권장하는 후속 확인

1. 별도의 비교용 복사본에서 `add`의 변경은 유지하고 `subtract`만 `return a - b;`로 되돌린다.
2. 기존 허용 목록을 유지한 채 ScopeCheck를 다시 실행한다. 다른 차이가 없다면 예상 판정은 `IN_SCOPE`이고 예상 종료 코드는 `0`이다.
3. 함수 동작은 별도로 확인한다. 예를 들어 `add(5, 2)`의 기대값은 `7`, `subtract(5, 2)`의 기대값은 `3`이다.

이 검토는 공유된 자료의 읽기 전용 분석이다. 후속 확인 항목은 제안이며 검토 과정에서 코드를 수정하거나 테스트를 실행하지 않았다. 도구의 판정과 허용 목록은 그대로 유지했으며 변경 수용 여부는 사용자가 결정한다.
