핵심 코드와 cowtest까지 다 확인했어. Part 3는 설계 결정이 several 군데 있어서, Part 2 때처럼 **흐름 + 끼어드는 모든 경로 + 까다로운 지점**을 먼저 정리할게. (구현 들어가기 직전 단계로 봐줘.)

---

## A. Part 2의 한계 = Part 3의 출발점

지금 `uvmcopy`는 데이터 페이지는 COW 공유하지만, **자식은 walk→mappages로 자기 L0/L1/L2를 통째로 새로 만들어**. 
그래서 cowtest PHASE2에서 L0이 +120 튀었지(자식 10명 × 각자 heap 10 L0 + base 2 L0).

**Part 3 목표:** fork 때 **L0 page-table page 자체를 부모와 공유** → 자식이 L0을 새로 안 만듦. 
대신 누군가 그 공유 L0 안의 PTE를 바꿔야 할 때(write로 데이터 페이지 private화, 새 매핑 설치 등) **먼저 그 L0을 private copy**(`ensure_private_l0`)한 뒤 수정.

목표 수치(README, Part2+3 완성본): PHASE2 L0 **+20**(자식당 2, heap 10 L0은 공유), PHASE3 write 100회 → **freemem −200, L0 +100**(write마다 L0 복사 1 + 데이터 복사 1).

---

## B. 새 데이터 구조

1. **`PTE_L0COW (1L<<9)`** — non-leaf **L1 PTE**에 set. "이 L1이 가리키는 L0은 공유 중"이라는 뜻.
2. **L0 refcount = 기존 `pref.refcnt[]` 재사용.** L0도 kalloc으로 받은 물리 페이지라 `pa/PGSIZE`로 자연스럽게 인덱싱돼. 추가 테이블 불필요 — 데이터 페이지와 똑같이 refinc/refdec.
3. **`ptpages[0]` 의미 고정:** "실제 할당된 물리 L0 페이지 수". 공유는 ++ 안 함. **private copy로 새 L0이 생길 때만 ++**, **마지막 ref가 사라져 free될 때만 −−**.

---

## C. fork(`uvmcopy`) 재구성 — 페이지 단위 → **L0 단위** 순회

Part 2는 va를 4KB씩 돌았지만, Part 3는 **L0(2MiB) 단위**로 봐야 해:

```
[0, sz)를 L0SPAN(2MiB) 단위로 순회:
  부모 L2→L1을 walk해서 이 구간을 덮는 L1 PTE / L0 찾기
  L0이 "공유 가능한 ordinary user L0"이면:
    1) 자식의 L2→L1을 walk(alloc=1)로 만들되 L1까지만   ← 새 helper 필요 (walk_l1)
    2) 자식 L1 PTE ← 같은 L0 물리주소 | PTE_V | PTE_L0COW
    3) 부모 L1 PTE에도 PTE_L0COW set
    4) refinc(L0)          // ptpages[0]은 건드리지 않음
    5) 그 L0 안의 writable leaf PTE마다: W끄고 COW켜고 refinc(data)
       (PTE가 부모/자식 공유라 한 번만 손대면 양쪽 반영)
  공유 불가하면 → Part 2 방식 fallback (자식 L0 새로 만들고 데이터만 COW 공유)
```

- 자식은 **자기 L2·L1을 가짐**(공유 X), **L0만 공유**. → `walk`를 L1에서 멈추는 helper가 필요.
- trapframe/trampoline은 high VA라 `[0,sz)` 밖 → 공유 대상 아님(자식이 `proc_pagetable`에서 이미 자기 것으로 가짐). 그래서 `[0,sz)` L0만 돌면 전부 ordinary → 사실상 항상 공유 가능. "conservative 체크"는 안전장치.

---

## D. `ensure_private_l0(pagetable, va)` — Part 3의 심장

leaf PTE를 **수정하기 직전** 반드시 호출:

```
va가 속한 L1 PTE를 찾는다 (없으면 alloc).
PTE_L0COW 없으면 → 이미 private, 그냥 성공 반환.
있으면 (공유 중):
  new = kalloc()                         // 새 L0
  memmove(new, oldL0, PGSIZE)            // 512 PTE 복사
  L1 PTE ← PA2PTE(new) | PTE_V           // L0COW clear, new 가리킴
  ptpages[0]++                           // 진짜 새 L0 생성
  if refdec(oldL0) == 0 { kfree(oldL0); ptpages[0]--; }   // 마지막이면 정리
  sfence_vma()
```
멀티 hart: lock 잡고 L1 PTE 재확인(3.6 — 두 hart가 같은 공유 L0을 동시에 private화 시도하면 한 번만).

---

## E. `ensure_private_l0`를 불러야 하는 **모든 leaf-PTE 수정 경로**

공유 L0 안의 PTE를 건드리는 커널 경로는 전부 앞에 끼워야 해 (이게 빠지면 다른 프로세스 주소공간 오염):

| 경로                   | 왜                                                      |
| ---------------------- | ------------------------------------------------------- |
| `cowfault`             | 데이터 페이지 private화하며 leaf PTE 갱신               |
| `copyout`              | 커널이 user 페이지에 write (Part 2 처리에 L0 보장 추가) |
| `mappages` (user일 때) | 새 leaf 설치 — 공유 L0에 직접 깔면 안 됨                |
| `uvmalloc`             | sbrk 성장: 새 heap 매핑 (mappages 경유)                 |
| `uvmclear`             | exec stack guard의 PTE_U clear                          |
| `vmfault`              | lazy alloc 새 매핑                                      |

---

## F. exit/teardown 재구성 — **가장 까다로운 부분** (2단계 refcount 정산)

fork에서 L0 공유 시 **L0과 그 안의 데이터 페이지를 둘 다 refinc**했어(소유 프로세스 수만큼). 
그래서 exit 때 두 개를 다 정산해야 해. 핵심 제약: **공유 L0의 PTE를 0으로 쓰면 안 됨**(다른 소유자가 깨짐).

현재 `uvmfree` = `uvmunmap(0,sz,1)` + `freewalk`. 두 군데 수정:

1. **`uvmunmap(do_free=1)`**: leaf의 L0이 공유(L0COW)면 → `kfree(pa)`(=데이터 refdec, 내 몫 하나 내림)는 하되 **`*pte = 0`을 건너뜀**.
2. **`freewalk`**: L1 PTE가 L0COW면 → 그 L0으로 **재귀하지 않고** `refdec(L0)`만. 0이면 그제서야 `kfree(L0)`+`ptpages[0]--`. 내 L1 entry는 clear(내 L1은 private라 안전).

정산 검증 (부모→자식 순 exit, 데이터 Di·L0 X 모두 fork 때 2):
```
부모 exit: uvmunmap Di refdec 2→1(유지, *pte=0 skip); freewalk X refdec 2→1(유지)
자식 exit: uvmunmap Di refdec 1→0(free); freewalk X refdec 1→0(free, ptpages[0]--)
```
→ Di·X 모두 정확히 한 번씩 free, ptpages[0]도 균형. ✅

---

## G. 권장 구현 순서

1. `riscv.h`: `PTE_L0COW (1L<<9)`
2. `vm.c`: `walk_l1` helper(L1에서 멈춤) → `ensure_private_l0`
3. `vm.c`: 각 leaf-수정 경로(E 표)에 `ensure_private_l0` 삽입
4. `vm.c`: `uvmcopy`를 L0 공유로 재구성
5. `vm.c`: `uvmunmap`/`freewalk` teardown 정산
6. `defs.h`: 선언 추가
7. PART3 빌드(`-DPART3`)로 cowtest + usertests -q 검증, ptpages/freemem 목표 수치 대조

전부 **`#if defined(PART2) || defined(PART3)`** 위의 Part 2 머신러리를 그대로 쓰고, **L0 공유 관련(B~F)만 `#ifdef PART3`** 로 더 감싸. (Part 3 grader는 `-DPART3`만 켜는데, 그 안에서 `defined(PART2)||defined(PART3)`가 참이라 Part 2 COW도 살아있음.)

---

가장 신경 쓸 부분은 **F(teardown 2단계 정산)** 와 **E(모든 leaf-수정 경로 커버)** 야. 여기 누락되면 leak이나 타 프로세스 오염이 나거든. 이 설계대로 진행할까? 아니면 특정 부분(예: `uvmcopy` L0 순회 구조나 teardown 방식)을 더 구체화하고 시작할까?