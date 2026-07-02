# 운영체제 PA3 정리: CPU Hotplugging

> 기반 자료: `README.md`, `Lab3.pdf`
> 과제명: **Project #3: CPU Hotplugging**
> 마감: **2026년 5월 3일 일요일 23:59**

---

## 1. 과제 전체 목표

이번 PA3의 핵심은 **xv6에서 실행 중인 hart, 즉 CPU core를 런타임에 끄고 켤 수 있도록 CPU hotplugging을 구현하는 것**이다.

CPU hotplugging은 운영체제가 실행 중인 상태에서 특정 CPU core를 online/offline 상태로 바꾸는 기능이다. 실제 시스템에서는 전력 관리, cloud 환경에서의 elastic scaling, fault isolation, recovery 등에 사용된다.

이번 과제에서는 단순히 변수를 하나 두고 “CPU가 꺼졌다”고 표시하는 것이 아니라, 다음 요소들이 함께 맞물리도록 구현해야 한다.

- scheduler
- interrupt
- multiprocessor hardware
- M-mode trap handler
- CLINT / MSI
- `wfi`

구현해야 하는 syscall은 다음 5개다.

```c
int hartid(void);
int hartmask(void);
int hartpin(int mask);
int hartoff(int hartid);
int harton(int hartid);
```

그리고 이 syscall 구현과 함께, **M-mode trap handler인 `kernel/machinevec.S`도 직접 구현해야 한다.**

---

## 2. 배경 개념

### 2.1 Hart란?

RISC-V에서 **hart**는 hardware thread, 즉 독립적으로 instruction stream을 실행하는 하드웨어 실행 단위다.

xv6 과제에서는 hart를 사실상 CPU core처럼 생각하면 된다.

예를 들어 QEMU를 다음처럼 실행하면,

```bash
-smp 4
```

xv6는 hart 0, 1, 2, 3 총 4개의 hart를 사용할 수 있다.

---

### 2.2 RISC-V Privilege Mode

RISC-V에는 대표적으로 세 가지 privilege mode가 있다.

| Mode | 의미 | 역할 |
|---|---|---|
| M-mode | Machine mode | 가장 높은 권한. 하드웨어 제어, machine CSR 접근 가능 |
| S-mode | Supervisor mode | OS kernel이 실행되는 모드 |
| U-mode | User mode | user process가 실행되는 모드 |

일반적인 xv6 kernel 코드는 S-mode에서 실행된다.  
하지만 이번 과제에서는 hart를 멈추고 깨우는 저수준 제어가 필요하기 때문에 S-mode만으로는 충분하지 않고, **M-mode와의 협력**이 필요하다.

즉, 이번 과제는 다음 두 영역을 모두 다룬다.

- S-mode: xv6 kernel, syscall, scheduler
- M-mode: machine trap handler, MSI 처리, `wfi` park/unpark

---

### 2.3 Trap, Exception, Interrupt

RISC-V에서 **trap**은 exception과 interrupt를 모두 포함하는 큰 개념이다.

| 구분 | 설명 | 예시 |
|---|---|---|
| Exception | 현재 실행 중인 instruction 때문에 발생 | illegal instruction, page fault, `ecall` |
| Interrupt | 외부/타이머/소프트웨어 신호 때문에 비동기적으로 발생 | timer interrupt, external interrupt, software interrupt |

trap이 발생하면 hart는 원인을 CSR에 기록하고 trap handler로 이동한다.

대표적인 CSR은 다음과 같다.

| CSR | 의미 |
|---|---|
| `mcause` / `scause` | trap 원인 |
| `mepc` / `sepc` | trap 발생 시점의 PC |
| `mtvec` / `stvec` | trap handler 시작 주소 |
| `mstatus` / `sstatus` | interrupt enable, previous mode 등 상태 정보 |

이번 과제에서 특히 중요한 trap은 다음 두 가지다.

| Trap | 중요 이유 |
|---|---|
| S-mode에서 발생한 `ecall` | S-mode kernel이 M-mode에게 특정 작업을 요청하는 경로 |
| Machine Software Interrupt, MSI | 다른 hart에게 “꺼져라” 또는 “깨어나라” 요청을 전달하는 경로 |

---

### 2.4 M-mode Trap에서 일어나는 일

M-mode trap이 발생하면 hart는 하드웨어적으로 다음 작업을 원자적으로 수행한다.

1. 기존 `mstatus.MIE` 값을 `mstatus.MPIE`에 저장
2. interrupt disable
3. 이전 privilege mode를 `mstatus.MPP`에 저장
4. 현재 PC를 `mepc`에 저장
5. trap 원인을 `mcause`에 저장
6. `mtvec` 주소로 jump
7. M-mode에서 trap handler 실행

반대로 `mret`을 실행하면 다음 일이 일어난다.

1. `mstatus.MIE`를 `mstatus.MPIE`로부터 복원
2. 이전 privilege mode를 `mstatus.MPP`로부터 복원
3. `mstatus.MPIE`를 1로 설정
4. `mepc`를 PC로 복사
5. 해당 PC에서 실행 재개

따라서 `machinevec.S`를 구현할 때는 다음 CSR을 정확히 다루는 것이 중요하다.

- `mcause`
- `mepc`
- `mscratch`
- `mtvec`
- `mie`
- `mstatus`

---

### 2.5 Trap Delegation

기본적으로 xv6에서는 많은 trap이 S-mode로 delegate된다.  
이 delegation은 다음 CSR로 제어된다.

| CSR | 역할 |
|---|---|
| `medeleg` | exception delegation |
| `mideleg` | interrupt delegation |

하지만 이번 과제에서 M-mode가 직접 처리해야 하는 trap이 있다.

- S-mode에서 발생한 `ecall`
- Machine Software Interrupt, MSI

따라서 특정 trap이 S-mode로 위임되지 않고 M-mode trap handler로 들어오도록 설정해야 한다.

---

### 2.6 CLINT와 MSI

이번 과제에서 hart 간 신호 전달은 **MSI, Machine Software Interrupt**를 사용해야 한다.

MSI는 CLINT의 `msip` register를 통해 발생한다.

README skeleton에는 다음 매크로가 이미 제공된다.

```c
#define CLINT               0x2000000L
#define CLINT_MSIP(hartid)  (CLINT + 4*(hartid))
```

즉, hart `i`의 `msip` 주소는 다음과 같다.

```c
0x2000000 + 4 * i
```

MSI 동작 방식은 다음과 같다.

| 동작 | 의미 |
|---|---|
| target hart의 `msip`에 1 write | 해당 hart에 MSI 발생 |
| target hart의 `msip`에 0 write | pending MSI clear |
| `msip`는 level-triggered | 1인 동안 계속 interrupt pending |
| 이미 1인데 다시 1 write | 추가 interrupt가 queueing되지 않음 |

중요한 점은 **MSIP를 반드시 clear해야 한다**는 것이다.

MSIP를 clear하지 않으면 다음과 같은 문제가 생긴다.

```text
mret
→ interrupt가 아직 pending
→ 다시 M-mode trap
→ mret
→ 다시 trap
→ 무한 반복
```

따라서 MSI handler에서는 보통 자기 hart의 `CLINT_MSIP(hartid)`에 0을 써서 pending interrupt를 clear해야 한다.

---

### 2.7 WFI와 Parked State

hart를 off한다는 것은 실제로 CPU 전원을 물리적으로 끄는 것이 아니다.  
이번 과제에서는 hart를 **parked state**에 넣는다.

parked state란 다음 상태를 의미한다.

- 일반 process scheduling에 참여하지 않음
- M-mode에서 대기
- interrupt가 올 때까지 멈춤
- `harton()`에 의해 MSI가 오면 다시 깨어남

이를 위해 RISC-V의 `wfi` instruction을 사용한다.

```asm
wfi   # wait for interrupt
```

`wfi`는 interrupt가 올 때까지 hart의 실행을 멈춘다.  
이후 `harton()`이 해당 hart에 MSI를 보내면, parked hart가 깨어나고 다시 scheduler에 참여할 수 있어야 한다.

주의할 점은, 이미 interrupt가 pending 상태라면 `wfi`가 바로 return할 수 있다는 것이다.  
따라서 park 전에 불필요한 interrupt를 mask하거나 pending 상태를 정리하는 것이 중요하다.

---

## 3. 구현해야 하는 System Call

### 3.1 전체 syscall 목록

| Syscall | 번호 | 점수 영역 | 역할 |
|---|---:|---:|---|
| `hartid()` | 30 | 20점 | 현재 process가 실행 중인 hart ID 반환 |
| `hartmask()` | 31 | 20점 | 현재 online hart bitmask 반환 |
| `hartpin(int mask)` | 32 | 20점 | 현재 process를 특정 hart mask에 pinning |
| `hartoff(int hartid)` | 33 | 60점 | 특정 online hart를 offline으로 전환 |
| `harton(int hartid)` | 34 | 60점 | 특정 offline hart를 online으로 전환 |

Design Document는 별도로 20점이다.

---

### 3.2 `hartid()`

```c
int hartid(void);
```

현재 process가 실행 중인 hart의 ID를 반환한다.

주의할 점은 process가 scheduler에 의해 다른 hart로 이동할 수 있다는 것이다.  
따라서 같은 process가 `hartid()`를 여러 번 호출해도 매번 같은 값이 나온다고 보장되지 않는다.

다만 다음 경우에는 같은 값이 나올 수 있다.

- `hartpin()`으로 특정 hart에 고정한 경우
- online hart가 하나뿐인 경우
- scheduler가 우연히 같은 hart에서 계속 실행한 경우

---

### 3.3 `hartmask()`

```c
int hartmask(void);
```

현재 online 상태인 hart들의 bitmask를 반환한다.

예를 들어 반환값이 다음과 같다면,

```text
0b0101
```

이는 다음을 의미한다.

| Hart | 상태 |
|---:|---|
| hart 0 | online |
| hart 1 | offline |
| hart 2 | online |
| hart 3 | offline |

일반 규칙은 다음과 같다.

| bit | 의미 |
|---:|---|
| bit i = 1 | hart i online |
| bit i = 0 | hart i offline |

---

### 3.4 `hartpin(int mask)`

```c
int hartpin(int mask);
```

현재 process를 특정 hart 집합에서만 실행되도록 제한한다.

| mask 값 | 의미 |
|---|---|
| `mask == 0` | pinning 해제. 어떤 online hart에서도 실행 가능 |
| `mask != 0` | bit가 1인 hart에서만 실행 가능 |

예시는 다음과 같다.

```c
hartpin(1);   // 0b0001, hart 0에만 pinning
hartpin(14);  // 0b1110, hart 1, 2, 3에만 pinning
```

scheduler는 process를 실행할 때 다음 두 조건을 모두 만족해야 한다.

1. 해당 hart가 현재 online이어야 함
2. 해당 process의 pin mask에서 허용된 hart여야 함

즉, process가 어떤 hart에서 실행될 수 있는지는 다음 조건으로 결정된다.

```text
hart is online
AND
(process is unpinned OR hart is included in process pin mask)
```

`hartpin()` 호출 이후 현재 hart가 새 mask에서 허용되지 않는 경우, process는 즉시 `yield`되어 허용된 hart에서 다시 schedule될 수 있어야 한다.

새 process의 hart mask 초기값은 0이다.  
즉, 기본적으로는 특정 hart에 pinning되지 않고 어떤 online hart에서도 실행될 수 있다.

#### 반환값

| 반환값 | 의미 |
|---:|---|
| `0` | 성공 |
| `-1` | invalid mask |

`-1`이 되는 경우는 다음과 같다.

- mask가 valid hart를 하나도 허용하지 않음
- mask가 존재하지 않는 hart만 가리킴
- 현재 online hart 중 허용되는 hart가 하나도 없음
- 지원 hart 범위를 벗어난 bit가 켜져 있음

---

## 4. `hartoff()` / `harton()` 핵심 요구사항

### 4.1 `hartoff(int hartid)`

```c
int hartoff(int hartid);
```

지정한 hart를 offline 상태로 만든다.

핵심 요구사항은 다음과 같다.

1. 반드시 **MSI를 사용해서 target hart에 off 요청을 전달**해야 한다.
2. target hart는 아무 때나 즉시 멈추면 안 된다.
3. target hart가 **safe scheduling point**에 도달한 뒤에만 park되어야 한다.
4. park 상태에서는 M-mode로 전환하여 `wfi`를 실행해야 한다.
5. 완료 후 scheduler는 해당 hart를 더 이상 일반 scheduling에 사용하면 안 된다.
6. `hartmask()` 결과에서도 해당 hart가 offline으로 보여야 한다.

단순히 shared variable만 설정해서 target hart가 언젠가 읽게 하는 방식은 요구사항을 만족하지 않는다.  
반드시 MSI를 이용해 target hart에 요청을 전달해야 한다.

---

### 4.2 Safe Scheduling Point

target hart가 MSI를 받았다고 해서 바로 `wfi`에 들어가면 안 된다.

그 순간 target hart가 다음 상태일 수 있기 때문이다.

| 위험 상황 | 문제 |
|---|---|
| process 실행 중 | process가 갑자기 멈춤 |
| spinlock 보유 중 | 다른 hart들이 해당 lock을 기다리며 deadlock |
| kernel critical section 실행 중 | kernel state inconsistency 가능 |

따라서 target hart는 다음 조건을 만족하는 지점에서만 park되어야 한다.

| Safe point 조건 |
|---|
| 현재 실행 중인 process가 없음 |
| lock을 보유하고 있지 않음 |
| scheduler loop로 돌아온 상태 |
| scheduler가 runnable process를 scan하기 전 지점 |

즉, `hartoff()`의 핵심은 다음 흐름을 지키는 것이다.

```text
MSI 수신
→ off 요청 상태 기록
→ 바로 park하지 않음
→ 현재 하던 일을 마치고 scheduler로 복귀
→ scheduler safe point에서 M-mode 진입
→ offline 표시
→ wfi로 park
```

---

### 4.3 `harton(int hartid)`

```c
int harton(int hartid);
```

offline 상태로 parked 되어 있는 hart를 다시 online 상태로 만든다.

핵심 요구사항은 다음과 같다.

1. 반드시 MSI를 사용해서 target hart를 깨워야 한다.
2. target hart는 `wfi`에서 깨어난 뒤 필요한 execution context를 복원해야 한다.
3. 다시 normal kernel execution으로 돌아와 scheduler에 참여해야 한다.
4. 완료 후 `hartmask()` 결과에서 online으로 보여야 한다.

---

### 4.4 `hartoff()` / `harton()` 반환값

| 상황 | `hartoff()` | `harton()` |
|---|---:|---:|
| 성공 | `0` | `0` |
| invalid hart id | `-1` | `-1` |
| 자기 자신을 끄거나 켜려고 함 | `-2` | `-2` |
| 이미 offline | `-3` | - |
| 이미 online | - | `-3` |

동시에 여러 hart에서 `hartoff()`와 `harton()`이 호출될 수 있으므로, online/offline 상태 전환은 lock으로 serialize되어야 한다.

---

## 5. 개념적 동작 흐름

### 5.1 `hartoff()` 흐름

| 단계 | 요청 hart A | target hart B |
|---:|---|---|
| 1 | S-mode에서 hart B offline 요청 | |
| 2 | M-mode로 trap | |
| 3 | hart B에게 MSI 전송 | |
| 4 | hart B가 offline될 때까지 대기 | |
| 5 | | MSI 수신 |
| 6 | | 일단 S-mode로 복귀 |
| 7 | | scheduler safe point 도달 |
| 8 | | M-mode로 trap |
| 9 | | offline 표시 후 `wfi`로 park |
| 10 | hart B offline 확인 후 `hartoff()` 성공 반환 | |

핵심은 **MSI를 받은 즉시 park하지 않고, scheduler safe point까지 미뤄야 한다는 것**이다.

---

### 5.2 `harton()` 흐름

| 단계 | 요청 hart A | parked hart B |
|---:|---|---|
| 1 | S-mode에서 hart B online 요청 | |
| 2 | M-mode로 trap | |
| 3 | hart B에게 MSI 전송 | |
| 4 | hart B가 online될 때까지 대기 | |
| 5 | | `wfi`에서 깨어남 |
| 6 | | online 표시, interrupt/context 복원 |
| 7 | | S-mode로 복귀 |
| 8 | | scheduler 재진입 |
| 9 | hart B online 확인 후 `harton()` 성공 반환 | |

---

## 6. Skeleton Code와 수정 파일

### 6.1 작업 브랜치

PA3 skeleton은 `pa3` branch에 있다.

```bash
git clone https://github.com/snu-csl/xv6-riscv-snu
git checkout pa3
```

다운로드 후 `Makefile`의 `STUDENTID`를 다시 설정해야 한다.

---

### 6.2 주요 skeleton 파일

| 파일 | 역할 |
|---|---|
| `kernel/hotplug.h` | hotplug 관련 interface, `extern int nharts` 등 |
| `kernel/hotplug.c` | 5개 syscall stub, hotplug core logic 구현 위치 |
| `kernel/machinevec.S` | M-mode trap handler 구현 위치 |
| `kernel/memlayout.h` | `CLINT`, `CLINT_MSIP(hartid)` 정의 |
| `user/hart.c` | hart syscall 테스트 프로그램 |
| `user/task.c` | scheduling behavior 시각화용 테스트 프로그램 |

---

### 6.3 수정 가능 범위

제한 사항이 중요하다.

| 제한 | 내용 |
|---|---|
| 수정 가능 위치 | `./kernel` 디렉토리 내부만 |
| hotplug 관련 C 코드 | `kernel/hotplug.c`, `kernel/hotplug.h` |
| M-mode assembly | `kernel/machinevec.S` |
| QEMU 버전 | 8.2.0 이상 |
| syscall 번호 | 변경 금지 |

README에서 제시한 대략적인 수정 대상은 다음과 같다.

```text
kernel/hotplug.c     |  ++++++++++++++++++
kernel/hotplug.h     |  ++
kernel/machinevec.S  |  +++++++
kernel/proc.h        |  +
kernel/proc.c        |  ++
kernel/riscv.h       |  +++
kernel/trap.c        |  ++
```

주의할 점은 user directory 수정에 의존하면 안 된다는 것이다.  
채점 서버에서는 kernel directory 외부 변경이 반영되지 않을 수 있다.

---

## 7. 테스트 프로그램

### 7.1 `hart.c`: syscall 동작 확인

`hart.c`는 새로 추가한 hart management syscall을 직접 테스트하는 프로그램이다.

| 명령 | 의미 |
|---|---|
| `hart id` | 현재 process가 실행 중인 hart 출력 |
| `hart mask` | 현재 online hart mask 출력 |
| `hart off <hartid>` | 특정 hart offline 요청 |
| `hart on <hartid>` | 특정 hart online 요청 |

확인해야 하는 항목은 다음과 같다.

| 확인 항목 |
|---|
| `hart id`가 현재 실행 hart를 제대로 출력하는가 |
| online/offline에 따라 `hart mask`가 바뀌는가 |
| 자기 자신을 `hart off`하려 하면 실패하는가 |
| offline된 hart에서는 process가 schedule되지 않는가 |
| offline hart를 `hart on`하면 다시 scheduling에 참여하는가 |

---

### 7.2 `task.c`: scheduling behavior 시각화

`task.c`는 단순 syscall correctness보다, **scheduler가 hotplug 상태를 제대로 반영하는지**를 보기 위한 프로그램이다.

동작 구조는 다음과 같다.

| 대상 | 동작 |
|---|---|
| parent process | `hartpin(1)`로 hart 0에 고정 |
| child processes | `hartpin(14)`로 hart 1, 2, 3에만 고정 |
| parent | 중간에 hart 2 off/on, hart 3 off/on 수행 |
| 기대 결과 | hart 2 또는 3이 offline인 구간에는 해당 row에 scheduling log가 없어야 함 |

그래프에서 빈 구간, 즉 gap은 해당 hart가 offline이었던 구간을 의미한다.

---

### 7.3 graph 생성 절차

```bash
make qemu-log
```

xv6 shell에서 다음 실행:

```bash
task
```

task가 끝나면 QEMU 종료:

```text
Ctrl-a x
```

그러면 다음 파일이 생성된다.

| 파일 | 의미 |
|---|---|
| `xv6.log` | scheduling event log |
| `graph.png` | scheduling timeline 시각화 |

이미 log가 있다면 다음처럼 그래프만 다시 생성할 수 있다.

```bash
./graph.py xv6.log graph.png
```

log format은 다음과 같다.

```text
11659280 2 starts on 3
11676600 2 ends on 3
```

이는 PID 2가 hart 3에서 특정 tick interval 동안 실행되었다는 의미다.

---

## 8. Design Document 요구사항

Design Document는 별도 PDF로 제출해야 하며, 총 20점이다.

README에서 요구하는 section은 다음 세 가지다.

---

### 8.1 New data structures

작성할 내용:

| 항목 |
|---|
| 새로 추가한 자료구조 |
| 기존 자료구조 수정 사항 |
| 왜 필요한지 |
| CPU hotplugging 구현에서 어떤 역할을 하는지 |

예상 작성 대상은 예를 들어 다음과 같다.

| 가능 항목 | 설명 |
|---|---|
| global online hart mask | 현재 online hart 집합 |
| per-hart state | online/offline/offline-requested/parking 등 |
| per-process hart mask | `hartpin()` 구현용 |
| lock | hotplug 상태 전환 serialize |
| M-mode 관련 scratch/context | `machinevec.S` 처리용 |

---

### 8.2 Algorithm design

작성할 내용:

| 항목 |
|---|
| `hartoff()` 전체 흐름 |
| `harton()` 전체 흐름 |
| safe point를 어디로 잡았는지 |
| MSI를 어떻게 보내고 clear하는지 |
| `wfi` 진입/복귀 흐름 |
| scheduler와 hart pinning을 어떻게 연결했는지 |
| race condition을 어떻게 막았는지 |
| corner case 처리 |
| 시간/공간 최적화가 있다면 설명 |

corner case는 최소한 다음을 다루는 것이 좋다.

| Corner case |
|---|
| invalid hart id |
| 자기 자신을 off/on 요청 |
| 이미 offline인 hart off |
| 이미 online인 hart on |
| mask가 존재하지 않는 hart를 포함 |
| mask가 online hart와 교집합이 없음 |
| off 요청을 받은 hart가 lock을 잡고 있는 상황 |
| MSIP를 clear하지 않아 interrupt loop가 생기는 상황 |
| 여러 hart가 동시에 hotplug syscall 호출 |

---

### 8.3 Testing and validation

작성할 내용:

| 항목 |
|---|
| `hart.c` 기반 syscall 테스트 |
| `task.c` 기반 scheduling graph |
| `graph.py`로 생성한 `graph.png` 첨부 |
| 직접 만든 test case가 있다면 설명 |
| corner case 검증 방법 |
| 가장 시간이 오래 걸린 부분과 이유 |

특히 `task` 실행 결과로 생성한 graph에서 **hart 2, hart 3이 offline인 구간에 scheduling bar가 사라지고, online 이후 다시 나타나는지**를 보여주는 것이 중요하다.

---

## 9. 제출 및 운영 관련

### 9.1 제출 파일

제출해야 할 것은 두 가지다.

| 제출물 | 설명 |
|---|---|
| `xv6-{PANUM}-{STUDENTID}.tar.gz` | `make submit`으로 생성 |
| Design Document PDF | 구현 설명 보고서 |

명령어는 다음과 같다.

```bash
make submit
```

tar 파일은 `../xv6-riscv-snu` 디렉토리에 생성된다.

제출 횟수는 최대 30회이며, **FINAL로 표시한 버전만 채점**된다.

---

### 9.2 지각 제출과 slip day

| 항목 | 정책 |
|---|---|
| 마감 | 5월 3일 일요일 23:59 |
| 지각 패널티 | 하루마다 25% 감점 |
| slip day | 학기 중 최대 3일 |
| slip day 사용 방법 | 다음 과제 공지 전 submission server QnA board에 명시 |
| 주의 | 한 번 사용한 slip day는 취소 불가 |

---

### 9.3 질문

과제 관련 질문은 GitHub repo의 Issues tab에 올리면 된다.

주의할 점은 **코드를 업로드하면 안 된다**는 것이다.

---

## 10. 구현 관점 핵심 체크리스트

### 10.1 개념 체크

| 체크 |
|---|
| hart는 CPU 실행 단위다 |
| online hart만 scheduler에 참여해야 한다 |
| process별 hart pin mask가 scheduler에 반영되어야 한다 |
| hart off/on 요청은 MSI로 target hart에 전달해야 한다 |
| target hart는 safe point에서만 park되어야 한다 |
| park는 M-mode에서 `wfi`로 한다 |
| `wfi`에서 깨우는 것도 MSI다 |
| MSIP는 level-triggered이므로 반드시 clear해야 한다 |
| hotplug 상태 전환은 lock으로 serialize해야 한다 |

---

### 10.2 파일 체크

| 체크 |
|---|
| `kernel/hotplug.c`에 hotplug core logic 구현 |
| `kernel/hotplug.h`에 interface/state 선언 |
| `kernel/machinevec.S`에 M-mode trap handler 구현 |
| `kernel/proc.h`에 process별 hart pin mask 추가 가능 |
| `kernel/proc.c` scheduler 수정 |
| `kernel/riscv.h`에 필요한 CSR helper 추가 가능 |
| `kernel/trap.c`에서 MSI/offline request 관련 처리 연결 가능 |
| user directory 수정에 의존하지 않기 |

---

### 10.3 테스트 체크

| 체크 |
|---|
| `hart id` 여러 번 실행 시 정상 출력 |
| `hart mask`가 online/offline 반영 |
| `hart off <id>` 정상 동작 |
| `hart on <id>` 정상 동작 |
| 자기 hart off/on 요청 시 `-2` |
| 이미 off/on인 hart 요청 시 `-3` |
| invalid hart id 요청 시 `-1` |
| `hartpin(1)`, `hartpin(14)` scheduling 반영 |
| `task` 실행 후 `graph.png`에서 offline gap 확인 |
| MSIP clear 누락으로 인한 trap loop 없음 |
| lock 관련 deadlock 없음 |

---

## 11. 한 줄 요약

PA3는 **xv6 scheduler가 어떤 hart에서 process를 실행할 수 있는지 제어하는 기능과, RISC-V M-mode/MSI/WFI를 이용해 hart 자체를 안전하게 park/unpark하는 기능을 결합하는 과제**다.

핵심 난이도는 `hartoff()`에서 target hart를 바로 멈추지 않고 다음 순서를 지키는 데 있다.

```text
MSI 수신
→ safe scheduling point 도달
→ M-mode 진입
→ wfi park
→ harton()의 MSI로 wake up
→ scheduler 재참여
```
