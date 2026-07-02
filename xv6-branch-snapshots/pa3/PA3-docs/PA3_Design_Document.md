# Project #3: CPU Hotplugging — Design Document

## 0. 개요

본 프로젝트의 목표는 xv6 위에 **CPU hotplugging** 메커니즘을 구현하는 것임.
구체적으로는 다음 5개의 system call을 추가하고, 이를 동작시키기 위해 
RISC-V **M-mode trap handler**, **CLINT(MSI) 기반 IPI**, **`wfi`를 통한 안전한 park/unpark**, 그리고 **scheduler의 hart-affinity 처리**를 통합해야 함.

| Syscall | 번호 | 역할 |
|---|---:|---|
| `hartid()`   | 30 | process가 실행 중인 현재 hart ID 반환 |
| `hartmask()` | 31 | online hart bitmask 반환 |
| `hartpin()`  | 32 | 현재 process를 hart 집합에 pin |
| `hartoff()`  | 33 | online hart를 offline (parked)으로 전환 |
| `harton()`   | 34 | parked hart를 다시 online으로 전환 |

핵심 원칙은 다음과 같음.

1. **hart on/off 요청은 반드시 MSI(Machine Software Interrupt)로 전달함.**
2. **target hart는 “safe scheduling point”에 도달한 뒤에만 park됨.**
3. **park 상태는 M-mode에서 `wfi`를 실행하는 형태로 표현함.**
4. **online/offline 상태 전환은 단일 global lock으로 직렬화함.**
5. **scheduler는 항상 “현재 online이며 해당 process의 pin mask가 허용하는 hart”에서만 process를 실행함.**

---

## 1. New Data Structures

수정/추가는 모두 `kernel/` 디렉토리 내부에서만 이루어지며, 
hotplug 핵심 로직은 `kernel/hotplug.{c,h}`에 모음.

### 1.1 Per-hart 상태 (`enum hart_state`)

`kernel/hotplug.h`

```c
enum hart_state {
    HART_OFFLINE = 0,   // parked, M-mode wfi에서 대기 중
    HART_ONLINE  = 1,   // 정상 scheduler 참여 중
    HART_OFFLINE_REQUESTED, // hartoff() 요청 시 등록, target의 safe point 도달 대기
    HART_ONLINE_REQUESTED,  // harton() 요청 시 등록, parked hart의 wake 대기
};
```

각 hart의 상태를 4단계로 나누는 이유는 다음과 같음.

- **off 요청 등록 시점 ≠ 실제 park 시점** 
    - spec은 target hart가 MSI를 받은 뒤에도 곧바로 멈추지 않고 scheduler safe point까지 기다리도록 요구함. 따라서 `HART_OFFLINE_REQUESTED` 중간 상태가 필요함.
    - 반대로 `harton()`에서도 online 요청 등록 시점과 parked hart가 실제로 깨어나 scheduler에 복귀하는 시점은 다르므로, `HART_ONLINE_REQUESTED` 단계가 필요함.
- `hartmask()`는 `HART_ONLINE`인 hart만 1로 보고함.

### 1.2 Hotplug 전역 상태

`kernel/hotplug.c`

```c
struct spinlock  hotplug_lock;          // 전체 상태 전이 직렬화
int              hart_state_arr[NCPU];  // enum hart_state 값
volatile int     hart_park_ack[NCPU];   // target이 park 완료 후 1로 set
volatile int     hart_wake_ack[NCPU];   // target이 online 복귀 후 1로 set
```

- `hotplug_lock`
    - `hartoff()` / `harton()` 사이의 race를 막기 위한 단일 spinlock. 
       README의 “Simultaneous invocations of `harton()` and `hartoff()` from different harts must be properly serialized with locks” 요구사항을 만족
- `hart_state_arr[]`
    - 위 1.1의 hart 상태 배열.
- `hart_park_ack[]`, `hart_wake_ack[]`
    - hartoff/on을 요청 hart가 target hart의 완료를 polling하기 위한 ack flag. `volatile` 및 `__sync_synchronize()`로 visibility를 보장함.

실제 hart 수는 skeleton의 전역 변수 `int nharts`를 그대로 사용함.
`nharts`는 `hotplug_init()`에서 각 hart가 atomic increment하며, 다음 검증에 사용됨.
- `hartmask()`가 검사할 valid hart 범위
- `hartoff()` / `harton()`의 유효한 `hartid` 범위
- `hartpin()`의 mask 범위

### 1.3 Online hart bitmask helper

`hartmask()` 결과는 매번 다음과 같이 구성함.

```c
int hartmask_value(void) {
    int m = 0;
    for (int i = 0; i < nharts; i++)
        if (hart_state_arr[i] == HART_ONLINE)
            m |= (1 << i);
    return m;
}
```

bitmask를 별도 변수로 캐싱하지 않고 매 호출마다 재계산하는 이유는 다음과 같음.

- hart 수는 최대 `NCPU = 8`로 매우 작아 비용이 무시해도 됨.
- 별도 캐시를 두면 상태 전이마다 mask를 update해야 하고, 추가 consistency 문제가 생김.
- 단일 `hart_state_arr[]` 배열이 source-of-truth이므로 design상 더 단순함.

`hartmask_value()`는 `hotplug_lock`을 이미 잡은 상태에서 호출하는 내부 helper임.
함수 내부에서는 `hotplug_lock`을 다시 acquire하지 않음.

### 1.4 `struct proc` 확장

`kernel/proc.h`

```c
struct proc {
    ...
    int hart_mask;     // hartpin()에 의한 pinning. 0 = 제한 없음.
};
```

- 새 process의 `hart_mask`는 `allocproc()`에서 0으로 초기화함 (spec: “its hartmask is initialized to 0 by default”). 
- `kfork()`도 자식의 `hart_mask`를 명시적으로 0으로 설정하여 부모의 pinning이 자식에 상속되지 않도록 함.
    - `task.c`에서 부모는 hart 0, 자식은 hart 1/2/3에 각각 pin하는 시나리오와 일치함.

### 1.5 M-mode 전용 scratch & stack

`machinevec.S`는 S-mode 커널 컨텍스트로부터 trap되어 들어오므로 M-mode 진입 시점에 자유롭게 쓸 수 있는 레지스터가 없음. 
표준 RISC-V 관용대로 `mscratch`를 이용해 per-hart M-mode scratch 영역 확보.

```c
struct mscratch_area {
    uint64 saved_regs[32];  // M-mode trap 동안 임시 저장할 GPR
    uint64 m_sp;            // M-mode 전용 스택 top
};

__attribute__((aligned(16))) static struct mscratch_area mscratch[NCPU];
__attribute__((aligned(16))) static char mstack[NCPU][4096];
```

부팅 시 각 hart의 `start()` 단계 (정확히는 `hotplug_init()` 안)에서 다음을 수행함.

```c
mscratch[id].m_sp = (uint64)&mstack[id][4096];
w_mscratch((uint64)&mscratch[id]);
w_mtvec((uint64)machinevec);    // PA3에서 새로 설정
```

이렇게 두면 `machinevec`은 trap 진입 직후 `csrrw t0, mscratch, t0`로 scratch 영역의 주소를 얻어, 
거기서 GPR을 안전하게 save/restore할 수 있음.

### 1.6 M-mode call command

S-mode kernel이 직접 CLINT를 조작하지 않고 M-mode에 요청을 전달하기 위해,
S-mode `ecall`의 `a7`에 command 번호를 넣음.

```c
enum mcall_cmd {
    MCALL_PARK     = 1,  // 현재 hart를 M-mode wfi park 경로로 진입
    MCALL_SEND_MSI = 2,  // a0에 담긴 target hart의 CLINT_MSIP에 1 write
};
```

사용 위치는 다음 두 곳임.

- `hartoff()` / `harton()`은 `MCALL_SEND_MSI`로 target hart에게 MSI를 보냄.
- scheduler safe point에 도달한 target hart는 `MCALL_PARK`로 M-mode park path에 들어감.
- CLINT `msip`는 level-triggered이므로, 이미 pending인 상태에서 다시 1을 써도 추가 MSI가 queueing되지 않음.

### 1.7 요약

| 자료구조 | 위치 | 목적 |
|---|---|---|
| `enum hart_state` | `hotplug.h` | hart의 4단계 상태 표현 |
| `hotplug_lock`, `hart_state_arr[]`, `hart_park_ack[]`, `hart_wake_ack[]` | `hotplug.c` | 전역 lock + per-hart 상태 + ack flag |
| `int nharts`      | `hotplug.c` | skeleton 제공 전역 hart 수 카운터 |
| `int hart_mask`   | `proc.h`    | `hartpin()` 결과 저장 |
| `mscratch_area[]`, `mstack[]` | `hotplug.c` | per-hart M-mode 컨텍스트 |
| `enum mcall_cmd`  | `hotplug.h` | S-mode에서 M-mode로 전달하는 hotplug command |

---

## 2. Algorithm Design

### 2.1 부팅 / 초기화 흐름

`start.c`의 `start()`는 모든 hart에서 `hotplug_init()`을 호출함. 
PA3에서는 `hotplug_init()`을 다음과 같이 확장함.

```c
void hotplug_init(void) {
    int id = r_mhartid();

    // (a) 전체 hart 수 카운트
    __sync_fetch_and_add(&nharts, 1);

    // (b) trap delegation 재설정
    w_medeleg(0xffff & ~(1 << 9));   // S-mode ecall은 M-mode가 처리
    w_mideleg(0xffff & ~(1 << 3));   // MSI는 M-mode가 처리

    // (c) S-mode interrupt enable bits
    w_sie(r_sie() | SIE_SEIE | SIE_STIE);

    // (d) M-mode trap vector / scratch / stack 준비
    mscratch[id].m_sp = (uint64)&mstack[id][4096];
    w_mscratch((uint64)&mscratch[id]);
    w_mtvec((uint64)machinevec);

    // (e) M-mode software interrupt 활성화
    w_mie(r_mie() | MIE_MSIE);

    // (f) 초기 상태 등록 (hart 0이 lock initlock 담당)
    if (id == 0) initlock(&hotplug_lock, "hotplug");
    hart_state_arr[id] = HART_ONLINE;
}
```

부팅 시점에서는 모든 hart가 `HART_ONLINE` 상태로 시작하며, `hartmask()`는 `(1 << nharts) - 1`을 반환함.

#### 2.1.1 Trap delegation 정책 요약

이번 PA3에서 M-mode가 직접 처리해야 하는 trap은 정확히 두 가지임.

| Trap | mcause | 처리 위치 | 이유 |
|---|---|---|---|
| Machine software interrupt (MSI) | `(1<<63) \| 3` | M-mode (`machinevec`) | hart on/off의 IPI 전달 메커니즘. CLINT의 `msip`을 직접 clear해야 하며, `wfi`에서의 wake-up 신호도 이 경로로 들어옴. |
| Environment call from S-mode | `9` | M-mode (`machinevec`) | `enter_park()`가 S-mode `ecall`을 사용해 park 요청을 M-mode로 전달함. |

이를 위한 CSR 설정은 `hotplug_init()`에서 다음과 같이 수행함.

- `medeleg`
    - 기본 `0xffff`에서 **비트 9를 끈다** → S-mode `ecall`이 S-mode가 아닌 M-mode로 trap됨.
- `mideleg`
    - 기본 `0xffff`에서 **비트 3을 끈다** → Machine software interrupt가 S-mode로 위임되지 않고 M-mode가 직접 처리함.
- `mie`에서 `MSIE`를 켜서 M-mode가 MSI를 받을 수 있도록 함.

### 2.2 `hartid()` / `hartmask()` / `hartpin()`

#### `hartid()`

`r_tp()`는 xv6에서 hart의 logical id로 사용됨 (`start.c`에서 `w_tp(r_mhartid())`).
따라서:

```c
uint64 sys_hartid(void) {
    push_off();
    int id = (int)r_tp();
    pop_off();
    return id;
}
```

`push_off/pop_off`로 감싸서 호출 도중 timer interrupt에 의한 hart migration이 일어나도 `r_tp()`가 의미 있는 값을 반환하도록 함.

#### `hartmask()`

```c
uint64 sys_hartmask(void) {
    acquire(&hotplug_lock);
    int m = hartmask_value();
    release(&hotplug_lock);
    return m;
}
```

전역 lock 안에서 읽는 이유는 동시에 진행 중인 `hartoff/harton`과의 atomic한 관찰을 보장하기 위함.

#### `hartpin(int mask)`

```c
uint64 sys_hartpin(void) {
    int mask;
    argint(0, &mask);

    if (mask < 0)                                  return -1;  // 유효하지 않은 mask
    if (mask & ~((1 << nharts) - 1))               return -1;  // 존재하지 않는 hart bit 포함

    struct proc *p = myproc();
    push_off();
    int cur = (int)r_tp();
    pop_off();
    int need_yield = 0;

    acquire(&hotplug_lock);

    if (mask != 0) {
        int allowed = mask & hartmask_value();      // 현재 online이면서 pin 가능한 hart
        if (allowed == 0) {
            release(&hotplug_lock);
            return -1;                              // online인 허용 hart 없음
        }
    }

    acquire(&p->lock);
    p->hart_mask = mask;
    need_yield = (mask != 0) && ((mask & (1 << cur)) == 0);  // 현재 hart가 허용되지 않는 경우 true
    release(&p->lock);
    release(&hotplug_lock);

    if (need_yield)
        yield();   // 즉시 허용된 hart로 재배치

    return 0;
}
```

핵심은 다음 네 가지임.

1. mask가 0이면 “pinning 해제”이며, mask가 nharts 범위를 벗어나면 `-1`임.
2. mask가 0이 아니라면 pin의 적어도 한 비트는 현재 online hart와 겹쳐야 함.
3. online mask 검증과 `p->hart_mask` 갱신은 `hotplug_lock` 안에서 한 번에 처리함.
   - 검증 직후 다른 hart가 hotplug 전이를 시작하여 `hartpin()` 성공 조건이 뒤집히는 race 방지.
4. mask가 새로 설정된 뒤 현재 hart가 허용되지 않으면 즉시 `yield()` 함.
   - spec의 “If the current hart is not permitted by the new mask, the calling process should immediately yield the CPU”를 만족

lock order는 항상 `hotplug_lock -> p->lock`으로 고정함. 
scheduler는 `hotplug_lock`을 잡은 상태에서 `p->lock`을 기다리지 않으므로 deadlock을 만들지 않음.
`hartpin()` 성공 이후 별도의 `hartoff()`로 allowed online hart가 사라질 수는 있음.
이 경우 해당 process는 runnable 상태로 남아 있다가 mask에 포함된 hart가 다시 online될 때 schedule되며, scheduler는 online이 아니거나 mask에 없는 hart에서 process를 실행하지 않음.

### 2.3 Scheduler 통합

`scheduler()`는 process를 고르기 전과 실제 실행 직전에 target hart의 상태를 확인함.

```c
int self = (int)r_tp();

if (hart_state_arr[self] == HART_OFFLINE_REQUESTED) {
    enter_park();   // wfi 상태에서 대기 후 wake-up 시점에 return
    continue;       // wake-up 후 다시 처음부터 scheduler loop 진입
}

for (p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);

    // scheduler loop 안에서 MSI를 받은 경우를 처리함.
    // lock을 잡은 채 park하지 않고, p->lock을 먼저 놓고 park path로 이동.
    if (hart_state_arr[self] == HART_OFFLINE_REQUESTED) {
        release(&p->lock);
        enter_park();          // wfi 상태에서 대기 후 wake-up 시점에 return
        goto next_round;       // wake-up 후 outer scheduler loop 재시작
    }

    if (p->state == RUNNABLE &&
        (p->hart_mask == 0 || (p->hart_mask & (1 << self))))
    {
        ...
    }
    release(&p->lock);
}

next_round:
    continue;
```

즉 RUNNABLE process를 고를 때 `hart_mask`가 0이거나, 
현재 hart 비트가 켜져 있는 process만 선택함. 이로써 `hartpin()`이 즉시 scheduler에 반영됨.

또한 `HART_OFFLINE_REQUESTED`인 hart는 process 선택을 시도하지 않고 곧장 park 경로로 넘어감. 
**이 분기점이 spec에서 말하는 “safe scheduling point”** 임.

이 시점에서는 `c->proc == 0`, intr 비활성, `noff == 0`이 보장됨.
같은 조건을 `for` loop 내부에서도 다시 확인하므로, scheduler가 RUNNABLE process를 scan하는 도중 MSI를 받은 경우에도 새 process를 실행하기 전에 park 요청을 처리함.

park 이후 깨어난 경우, 원래 흐름을 그대로 실행하지 않고 outer scheduler loop을 재시작함.

### 2.4 `hartoff(int hartid)` 흐름

```c
uint64 sys_hartoff(void) {
    int target;
    argint(0, &target);

    if (target < 0 || target >= nharts)                return -1;
    push_off();
    int self = (int)r_tp();
    pop_off();
    if (target == self)                                return -2;

retry:
    acquire(&hotplug_lock);
    if (hart_state_arr[target] == HART_OFFLINE) {
        release(&hotplug_lock);
        return -3;
    }
    if (hart_state_arr[target] == HART_OFFLINE_REQUESTED ||
        hart_state_arr[target] == HART_ONLINE_REQUESTED) {
        release(&hotplug_lock);
        wait_hart_stable(target);                       // 전이 완료까지 대기 후 재판정
        goto retry;
    }

    hart_state_arr[target]  = HART_OFFLINE_REQUESTED;   // off 요청 등록
    hart_park_ack[target] = 0;
    __sync_synchronize();

    // M-mode ecall을 통해 target에게 MSI를 전달.
    mcall_send_msi(target);
    release(&hotplug_lock);

    // target이 실제 park될 때까지 대기 (busy wait + sync_synchronize).
    while (!hart_park_ack[target]) {
        __sync_synchronize();
    }
    return 0;
}
```

전이 중인 hart에 대한 subsequent request는 대기한 후, 전이가 완료되면 다시 판정함.
즉, `HART_OFFLINE_REQUESTED` 또는 `HART_ONLINE_REQUESTED`이면 해당 전이가 `HART_OFFLINE` 또는 `HART_ONLINE`으로 안정될 때까지 lock 밖에서 기다린 뒤, 
같은 syscall의 조건을 다시 판정함.
이를 위한 `wait_hart_stable` 구현은 2.7에서 설명.

target hart 쪽에서 일어나는 일은 다음과 같음.

1. **MSI 수신** (M-mode):
   `mcause = (1 << 63) | 3` (Machine software interrupt)으로 trap.
   `machinevec`는 다음을 수행함.
   - `mscratch`를 통해 GPR 임시 save
   - 자기 자신의 `CLINT_MSIP`에 0 write (level-triggered MSI clear)
   - 현재 `hart_state_arr[self]`를 확인:
     - `HART_OFFLINE_REQUESTED` → off 요청을 인지한 상태이므로 S-mode로 복귀.
     - 그 외 상태 → pending MSI만 clear하고 `mret`.
   - GPR 복원 후 `mret`

2. **S-mode 복귀** 후 일반 코드를 그대로 진행. 
   단, 현재 process는 곧 timer interrupt나 syscall 종료에 의해 yield되며 결국 scheduler loop로 돌아감. 
   따라서 “process 실행 중”이거나 “lock 보유 중”인 상태에서 즉시 멈추지 않음.

3. **scheduler safe point 도달**:
   `scheduler()` 진입 시 `hart_state_arr[self] == HART_OFFLINE_REQUESTED`를 발견하고 `enter_park()` 호출. 
   이 시점에서 `c->proc == 0`이고 어떤 spinlock도 보유하지 않음.

이 흐름은 spec의 다음 요구를 모두 만족함.

- “MSI를 사용해서 off 요청을 전달함.”
- “target hart는 process 실행 중이거나 lock 보유 중에 즉시 멈추지 않음.”
- “target hart는 M-mode로 전환하여 `wfi`를 실행함.”
- “MSI 수신과 park 진입 사이의 간격 최소화” (다음 scheduler tick 진입 시점).

### 2.5 Park / Unpark — `enter_park()`와 M-mode wfi loop

`enter_park()`는 S-mode에서 M-mode로 들어가기 위해 다음과 같이 ecall을 사용함.

```c
// kernel/hotplug.c
void enter_park(void) {
    // a7 = MCALL_PARK
    asm volatile("li a7, 1; ecall" ::: "memory");
    // 깨어난 뒤 여기로 복귀
}

void mcall_send_msi(int target) {
    register uint64 a0 asm("a0") = target;
    register uint64 a7 asm("a7") = MCALL_SEND_MSI;
    asm volatile("ecall" : "+r"(a0) : "r"(a7) : "memory");
}
```

그리고 `machinevec.S`는 S-mode `ecall` (`mcause = 9`)을 다음과 같이 처리함.

```text
machinevec:
    1) GPR save via mscratch
    2) read mcause:
        - mcause == 9         : S-mode ecall.
                                a7 값에 따라 MCALL_PARK 또는 MCALL_SEND_MSI 처리.
        - mcause == (1<<63|3) : Machine software interrupt.
                                S-mode 실행 중인 target hart가 off 요청 MSI를 받은 경우 처리함.
        - otherwise           : panic (이 외의 trap은 모두 S-mode에 delegated)
    3) MCALL_SEND_MSI handler:
        - a0의 target hart id를 읽음
        - *(uint32*)CLINT_MSIP(target) = 1
        - mepc += 4
        - mret
    4) MCALL_PARK handler:
        - hart_state_arr[self] = HART_OFFLINE
        - hart_park_ack[self] = 1   (요청 hart가 polling 중)
        - 자기 CLINT_MSIP(self)을 0으로 clear
        - 기존 mie 값을 scratch에 저장
        - mie에서 MSIE만 enable하고 timer/external interrupt는 mask
        - park loop:
              wfi
              harton()이 보낸 MSI 때문에 wfi가 return
              자기 CLINT_MSIP(self)을 0으로 clear
              hart_state_arr[self] == HART_ONLINE_REQUESTED이면 wake 처리
              그 외 spurious wake라면 다시 wfi
        - wake 처리:
              hart_state_arr[self] = HART_ONLINE
              hart_wake_ack[self] = 1
              저장해 둔 mie 값 복원
              mepc += 4
              mret 시 mepc = (ecall 다음 명령) → S-mode 복귀
```

설계 포인트:

- parked hart는 이미 `machinevec`의 `MCALL_PARK` handler 안에 있음.
  `harton()`이 MSI를 보내면 `wfi`가 return하고, 같은 M-mode handler의 wake path가 pending MSIP를 clear한 뒤 online 복귀 처리.
  이 방식은 nested M-mode trap으로 같은 `mscratch` save area를 덮어쓰는 문제를 만들지 않음.
- `wfi`가 timer/external interrupt 때문에 깨어나지 않도록, park 중에는 `mie`에서 MSIE만 남김. wake 후 원래 `mie` 값을 복원함.
- `wfi`는 enabled interrupt가 이미 pending이면 즉시 return할 수 있으므로, park에 들어가기 전 자기 `CLINT_MSIP(self)`을 clear하고 timer/external interrupt를 mask함. 
   park loop에서 `HART_ONLINE_REQUESTED`이 아닌 wake-up은 spurious wake로 보고 다시 `wfi`에 들어감.
- `mret`은 `mepc`로 돌아가는데, `mepc`는 ecall 시점에 자동으로 ecall 명령의 PC가 들어 있음. 
   따라서 wake 후 `mepc += 4`를 수행해 ecall 다음 명령(즉, `enter_park()` 호출 직후)으로 복귀시킴.
- off/on 요청자 역시 S-mode에서 CLINT를 직접 쓰지 않고 `MCALL_SEND_MSI` ecall을 통해 M-mode에서 target `msip`를 set함.

### 2.6 `harton(int hartid)` 흐름

```c
uint64 sys_harton(void) {
    int target;
    argint(0, &target);

    if (target < 0 || target >= nharts)                 return -1;
    push_off();
    int self = (int)r_tp();
    pop_off();
    if (target == self)                                 return -2;

retry:
    acquire(&hotplug_lock);
    if (hart_state_arr[target] == HART_ONLINE) {
        release(&hotplug_lock);
        return -3;
    }
    if (hart_state_arr[target] == HART_OFFLINE_REQUESTED ||
        hart_state_arr[target] == HART_ONLINE_REQUESTED) {
        release(&hotplug_lock);
        wait_hart_stable(target);                       // 전이 완료까지 대기 후 재판정
        goto retry;
    }

    hart_state_arr[target] = HART_ONLINE_REQUESTED;
    hart_wake_ack[target] = 0;
    __sync_synchronize();

    mcall_send_msi(target);                             // M-mode wake MSI
    release(&hotplug_lock);

    while (!hart_wake_ack[target])
        __sync_synchronize();

    return 0;
}
```

target hart의 동작:

1. parked hart는 `machinevec`의 park loop에서 `wfi` 중임.
2. `harton()`이 보낸 MSI 때문에 `wfi`가 return.
3. park loop가 자기 `CLINT_MSIP`을 0으로 clear.
4. state가 `HART_ONLINE_REQUESTED`이면 `HART_ONLINE`으로 갱신하고, `wake_ack`을 1로 설정함.
5. `mie` 등 park 진입 전 값을 복원함.
6. `mret` → ecall 다음 명령(즉, `enter_park()` return 지점)으로 복귀함.
7. `scheduler()` loop 다시 시작 → 정상 scheduling 재개

이로써 “MSI로 wake”, “execution context 복원”, “scheduler 재참여”라는 spec 요구가 모두 만족됨.

### 2.7 잠금(Locking) / 동시성

전이 시작은 반드시 `hotplug_lock`으로 직렬화함.

- `hartoff()`는 `HART_ONLINE -> HART_OFFLINE_REQUESTED` 전이만 시작함.
- `harton()`은 `HART_OFFLINE -> HART_ONLINE_REQUESTED` 전이만 시작함.
- syscall이 `HART_OFFLINE_REQUESTED` 또는 `HART_ONLINE_REQUESTED`를 보면 lock을 놓고 `wait_hart_stable(target)`로 안정 상태를 기다린 뒤 다시 판정함.
- FIFO 요청 순서는 보장하지 않으며, 안정 상태가 된 뒤 `hotplug_lock`을 먼저 획득한 syscall이 현재 hart state를 기준으로 전이를 시작하거나 에러를 반환함.
- 요청 hart는 MSI를 보낸 뒤 lock을 놓고 `hart_park_ack[]` 또는 `hart_wake_ack[]`를 기다림.

M-mode completion path는 `hotplug_lock`을 잡지 않음.
M-mode handler는 target hart 자신만 수행할 수 있는 완료 전이만 lock-free로 수행함.

- park 완료: `HART_OFFLINE_REQUESTED -> HART_OFFLINE`, `hart_park_ack[self] = 1`
- wake 완료: `HART_ONLINE_REQUESTED -> HART_ONLINE`, `hart_wake_ack[self] = 1`

각 완료 store 뒤에는 release fence를 둠. 
S-mode requester와 `wait_hart_stable()`은 acquire fence로 `hart_state_arr[]`와 ack flag를 관찰함.
(S-mode requester - ack flag, wait_hart_stable - state)

이 규칙을 쓰면 M-mode에서 spinlock을 acquire하지 않아도 되고, 
요청 hart가 lock을 잡은 채 target의 M-mode completion을 기다리는 deadlock도 생기지 않음.

```c
void wait_hart_stable(int target) {
    while (hart_state_arr[target] == HART_OFFLINE_REQUESTED ||
           hart_state_arr[target] == HART_ONLINE_REQUESTED)
        __sync_synchronize();
}
```

### 2.8 Corner Case 처리

| Case | 처리 |
|---|---|
| `hartoff/harton`에 음수 또는 ≥ `nharts`인 id | `-1` |
| `hartoff/harton`의 target이 자기 자신 | `-2` |
| 이미 offline에서 `hartoff` | `-3` |
| 이미 online에서 `harton` | `-3` |
| `HART_OFFLINE_REQUESTED`인 hart에 `hartoff/harton` | 전이 완료까지 기다린 뒤 안정 상태 기준으로 재판정 |
| `HART_ONLINE_REQUESTED`인 hart에 `hartoff/harton` | 전이 완료까지 기다린 뒤 안정 상태 기준으로 재판정 |
| `hartpin(mask)`의 mask 중 `nharts` 범위 밖 비트 set | `-1` |
| `hartpin(mask)`의 mask와 online hart의 교집합이 0 | `-1` |
| `hartpin(mask)` 검증 중 hotplug 전이 race | `hotplug_lock` 아래에서 online mask 검증과 `p->hart_mask` 설정을 함께 수행 |
| `hartpin()` 성공 이후 allowed hart가 모두 offline | process는 RUNNABLE로 남고, 허용 hart가 다시 online될 때까지 schedule되지 않음 |
| `hartpin(mask)` 후 현재 hart가 mask에 포함되지 않음 | 즉시 `yield()` |
| `hartoff()`로 마지막 online hart를 끄려는 시도 | spec상 명시되지 않음. 단, 자기 자신을 끄는 것은 `-2`로 막힘. “자신 외에 모두 끈” 상태에서 자기 자신을 끄려고 하면 `-2` 반환. 결과적으로 시스템은 항상 최소 1개의 online hart 유지. |
| MSIP를 clear하지 않아 trap loop 발생 | `machinevec`에서 항상 자기 `CLINT_MSIP`에 0을 write 하여 방지 |
| 동시에 두 hart에서 `hartoff(2)` | 첫 요청이 전이를 시작하고, 두 번째는 전이 완료 후 `HART_OFFLINE`을 보고 `-3` |
| timer interrupt에 의해 hart migration이 일어난 직후 `hartoff(self)` | `self == r_tp()`로 검증되므로 `-2` |
| park 중 timer/external interrupt | M-mode park path에서 MSIE만 남기고 mask하므로 wake에 영향 없음. wake 후 `mie` 복원 |

### 2.9 최적화

- **bitmask cache 미사용**
    - `hart_state_arr[]` 배열이 single source of truth. hart 수가 작아 매 호출 재계산이 오히려 단순/안전함 (1.3 참고).
- **busy wait + sync_synchronize**
    - 전이 시간이 짧고 (다음 timer/yield까지), 요청 hart는 하나뿐이므로 sleep/wakeup 메커니즘보다 가벼움.
- **scheduler 상태 검사 최소화**
    - scheduler loop 시작 지점과 process 실행 직전에만 `hart_state_arr[self]`를 확인하므로, off 요청 race를 막으면서도 hot path 비용을 작게 유지함.
- **M-mode handler 최소화**
    - GPR save/restore 외 work를 줄여 trap 비용을 낮춤.

---

## 3. Testing and Validation

### 3.1 `hart.c`를 사용한 syscall correctness 테스트

`-smp 4`로 부팅한 뒤 `user/hart.c`로 다음 케이스를 모두 확인함.

| 명령 | 기대 결과 |
|---|---|
| `hart id` 반복 호출 | 호출마다 0~3 중 하나, 시간이 흐르면 분포가 골고루 나옴 |
| `hart mask` | 초기 `O O O O`, 각 off/on에 따라 `.` 와 `O`가 교차로 변화 |
| `hart off <id>` (자신) | `-2`, 메시지 “can't turn on/off this hart” |
| `hart off <id>` (이미 off) | `-3` |
| `hart off <id>` (이미 on에서 정상 off) | `0`, 이후 `hart mask`에서 해당 비트가 `.` |
| `hart on <id>` (이미 on) | `-3` |
| `hart on <id>` (정상 on) | `0`, 이후 `hart mask`에서 해당 비트가 `O` |
| `hart off 99` 등 invalid | `-1` |

추가로 README의 예시 시나리오를 그대로 재현함.

```
$ hart off 1     -> O O . O
$ hart off 0     -> O O . .
$ hart off 3     -> can't turn on/off this hart  (현재 hart가 3인 경우)
$ hart off 3     -> . O . .                        (yield 후 다시 off 가능)
$ hart id        -> 2 (반복해도 항상 2 — 유일한 online hart)
$ hart on 1; hart on 0; hart on 3 -> 다시 O O O O
```

#### 3.1.1 검증 결과 — **PASS**

`make qemu CPUS=4`로 부팅 시 다음을 직접 확인함.

- 부팅 로그에 `hart 1 starting`, `hart 2 starting`, `hart 3 starting`이 모두 찍히고 `init: starting sh`까지 진행됨 → 4개 hart의 M-mode trap delegation, `mtvec`/`mscratch` 초기화, scheduler 진입 모두 정상.
- 위 표의 모든 명령이 기대 결과대로 동작 (정상 off/on은 `0`, 자기 자신 off는 `-2`, 중복은 `-3`, 범위 밖은 `-1`).
- README 1의 예시 시나리오 (hart 1 → 0 → 3 순으로 off, 마지막 hart에서 `hart id` 반복, 다시 on)도 그대로 재현됨.

이상 동작(hang, panic, 잘못된 mask 출력 등)은 발견되지 않음.

### 3.2 `task.c`와 `graph.png`를 통한 scheduling 검증

skeleton은 scheduling event를 기록하는 logging facility와 이를 timeline으로 시각화하는 `graph.py`를 제공함. 
`-DLOG`로 빌드된 kernel은 process가 특정 hart에서 실행을 시작하고 끝나는 시점을 `xv6.log`에 기록하며, 
`graph.py`는 이 log를 처리해 `graph.png`를 생성함.

실행 절차:

1. `make qemu-log`
2. xv6 shell에서 `task` 실행
3. `Ctrl-a x`로 QEMU 종료
4. `graph.py`가 `xv6.log`를 처리해 `graph.png` 생성 (graph.py 실행에 numpy가 필요해서 venv 세팅하여 실행)

출력 파일:

| 파일 | 의미 |
|---|---|
| `xv6.log` | scheduling event log |
| `graph.png` | per-hart scheduling timeline |

기대 그래프 형태 (4 행, 위에서부터 hart 0 ~ hart 3 가정):

| Hart | 시간대별 동작 |
|---|---|
| hart 0 | parent (`hartpin(1)`)이 항상 점유. 중간에 hartoff/harton API call |
| hart 1 | child들이 항상 어느 정도는 활동 (hartoff 대상이 아님) |
| hart 2 | `hartoff(2)` 직후~`harton(2)` 사이에는 **bar가 사라져야** 함 |
| hart 3 | `hartoff(3)` 직후~`harton(3)` 사이에는 **bar가 사라져야** 함 |

구현 후 생성한 `graph.png`를 skeleton reference인 `PA3-docs/graph.png`와 시각적으로 비교함.

검증 포인트는 다음과 같음.

1. hart 2 / hart 3의 inactive 구간이 실제로 spec이 예상한 시점에 존재하는가.
2. inactive 구간 동안 hart 1에 child가 더 자주 schedule되는가.
   (자식들은 `hartpin(14)`이므로 hart 2, 3이 비면 hart 1에 몰림.)
3. `harton()` 직후, 비어 있던 hart 2/3 행에 즉시 child bar가 다시 나타나는가.
4. 모든 hart가 다시 online이 된 뒤 child들이 정상 종료되어 parent의 `wait()`가 끝나는가.

#### 3.2.1 검증 결과 — **PASS**

`make qemu-log CPUS=4`로 logging kernel을 실행해 `xv6.log`를 얻고, 
venv (`numpy`, `matplotlib` 설치 후) 하의 `graph.py`로 `graph.png`를 생성하여 `PA3-docs/graph.png` (reference)와 직접 비교함.

| 위 검증 포인트 | 관찰 결과 |
|---|---|
| 1. hart 2 / hart 3 inactive 구간 | hart 2: `hartoff(2)` 직후~`harton(2)` 사이 막대 부재. hart 3: `hartoff(3)`~`harton(3)` 사이 막대 부재. 두 구간 모두 reference와 위치/길이가 일치. |
| 2. inactive 동안 hart 1로 child 집중 | hart 2/3가 빈 구간에 hart 1 행에서 PID 4–9가 빈틈없이 채워짐. |
| 3. `harton()` 직후 즉시 재개 | wake_ack 도착 후 다음 scheduler iteration에서 child bar가 즉시 다시 나타남 (gap이 거의 없음). |
| 4. 정상 종료 | 모든 child가 종료된 뒤 parent가 `wait()`에서 빠져나와 그래프 끝부분에 짧은 hart 0 bar (PID 3) 만 남음. |

또한 parent (PID 3) 는 **단 한 번도 hart 1/2/3에 등장하지 않고**, 
child (PID 4–9) 는 **단 한 번도 hart 0에 등장하지 않음**을 `xv6.log`에서 직접 확인 → `hartpin()` 의 affinity가 scheduler에 정확히 반영됨.

reference 그래프와 시각적으로 동일한 패턴이며, 이상 동작은 발견되지 않음.

### 3.3 직접 만든 테스트 시나리오

skeleton의 `user/hart.c`는 `hartpin()`을 직접 호출할 수 있는 sub-command를 제공하지 않고, 동시 호출(race) 시나리오도 노출하지 않으므로, 
이를 보강하기 위해 `user/` 아래에 두 개의 자동화 테스트 프로그램을 추가하여 실행함 (kernel 코드는 변경 없음).

#### `user/pintest.c` — `hartpin()` 직접 검증 + invalid mask + 자기 off

`-smp 4` 환경에서 다음 시나리오를 순차로 자동 검증함.

| 시나리오 | 입력 / 동작 | 기대값 |
|---|---|---|
| pinning 해제 | `hartpin(0)` | `0` |
| 자기 hart에 pin → 50회 `hartid()` 안정성 | `hartpin(1 << self)` 이후 반복 호출 | 항상 `self` 반환 |
| 다른 hart로 pin 시 즉시 yield | `hartpin(1 << other)` 직후 `hartid()` | `other` |
| 음수 mask | `hartpin(-1)` | `-1` |
| 범위 밖 비트만 있는 mask | `hartpin(0xF0)`, `hartpin(0xFF00)` | `-1` |
| 유효 + 범위 밖 비트 혼합 | `hartpin(0x10 \| (1<<self))` | `-1` |
| 허용 hart가 모두 offline인 mask | `hartoff(other)` 후 `hartpin(1<<other)` | `-1` (이후 `harton(other)` 로 복구) |
| 자기 자신 off | `hartpin(1<<self); hartoff(self)` | `-2` (간접: 스펙상 `-2`는 `hart.c`에서도 확인됨) |

#### `user/racetest.c` — `hartoff()` / `harton()` 동시 호출 직렬화 검증

부모는 hart 0에 `hartpin(1)`로 pin한 뒤 두 자식을 fork:
- **자식 A**: `hartpin(1<<1)` 후 `hartoff(2)`를 200회 반복
- **자식 B**: `hartpin(1<<3)` 후 `harton(2)`를 200회 반복

두 자식은 hart 1과 hart 3에서 동시에 hart 2를 두고 on/off를 경쟁함. 
모든 호출의 반환값은 spec상 `0` (성공) 또는 `-3` (이미 그 상태)만 허용되며, 그 외 값이나 hang/panic 발생 여부를 검사함.

#### 결과

- `pintest`: 위 표의 모든 expectation 통과 → `[pintest] ALL TESTS PASSED` 출력 확인. 
    - 특히 `hartpin(1<<other)` 직후 `hartid()`가 즉시 `other`로 바뀌는 점에서 spec의 “immediate yield” 요구사항 충족 확인.
- `racetest`: 두 자식 모두 200회 호출 동안 반환값이 `0` 또는 `-3`만 관찰됨 (`unexpected=0`). 
    - lockup, hang, panic 없음. 종료 후 hart 2를 online 상태로 복구. → `[racetest] PASS`.

또한 `racetest`의 400회 hotplug 호출은 **MSIP clear regression** 검증도 포함함. 누적 MSI로 인한 trap loop이 있었다면 console hang으로 이어졌겠지만, 정상 종료 완료.

### 3.4 가장 시간이 오래 걸린 부분

가장 많은 시간이 걸린 부분은 `hartoff()` / `harton()` 관련 전역 상태 정의와 전체 상태 전이 흐름 설계였음.
특히 `HART_OFFLINE_REQUESTED`, `HART_ONLINE_REQUESTED`, `HART_OFFLINE`, `HART_ONLINE` 사이의 의미를 명확히 나누고, 
각 상태가 `hartmask()`, scheduler, M-mode park/wake path에서 어떻게 해석되는지 일관되게 맞추는 작업이 가장 복잡했음.

또한 서로 다른 hart에서 여러 hotplug 요청이 동시에 들어오는 경우에도 전이가 atomic하게 이루어져야 하므로, 
`hotplug_lock`으로 전이 시작을 직렬화하고, 
중간 상태를 본 요청은 안정 상태까지 기다린 뒤 다시 판정하도록 설계하는 데 시간이 많이 걸림. 
FIFO 요청 순서까지 보장하지는 않되, 항상 현재 hart state를 기준으로 성공 또는 에러를 결정하도록 만드는 것이 핵심임.

---

## 4. 제한 사항 반영

- CPU hotplugging 구현 변경은 `./kernel` 디렉토리 내부 파일로 제한함.
- `user/`와 `Makefile` 변경은 3.3의 검증용 테스트 프로그램 추가 목적임.
- CPU hotplugging 핵심 함수와 정의는 `kernel/hotplug.c`, `kernel/hotplug.h`에 배치함.
- M-mode에서 실행되어야 하는 assembly code는 `kernel/machinevec.S`에 배치함.
- 테스트 환경은 QEMU 8.2.0 이상을 전제로 함.

---

## 5. 수정 파일 요약

### 5.1 핵심 구현 (`kernel/`)

| 파일 | 변경 내용 |
|---|---|
| `kernel/hotplug.h`    | `enum hart_state` (4단계), `enum mcall_cmd` (`MCALL_PARK`, `MCALL_SEND_MSI`), `nharts` extern, `hotplug_init()` / `hartmask_value()` / `wait_hart_stable()` / `enter_park()` / `mcall_send_msi()` / `hart_park_pending()` 선언, `MSCRATCH_*_OFF` 매크로 |
| `kernel/hotplug.c`    | per-hart `mscratch_area[]` / `mstack[]` (16-byte aligned), 전역 `hotplug_lock` + `hart_state_arr[NCPU]` + `hart_park_ack[NCPU]` + `hart_wake_ack[NCPU]`, `hotplug_init()` (medeleg/mideleg 재설정, mtvec/mscratch/mie 세팅), 5종 syscall (`sys_hartid/mask/pin/off/on`) 구현, `enter_park()` / `mcall_send_msi()` ecall wrapper |
| `kernel/machinevec.S` | M-mode trap entry — `mscratch` 통한 GPR save/restore, `mcause` 분기 (S-mode `ecall` #9 → `MCALL_PARK`/`MCALL_SEND_MSI`; MSI `(1<<63)\|3` → 자기 MSIP clear 후 mret), `MCALL_PARK` 핸들러 (state/ack 갱신, MSIP clear, `mie` 마스킹 후 `wfi` loop, wake 시 state/ack 복원·`mie` 복원), `MCALL_SEND_MSI` 핸들러 (`CLINT_MSIP[a0] = 1`) |
| `kernel/proc.h`       | `struct proc`에 `int hart_mask` 필드 추가 (SNU guard) |
| `kernel/proc.c`       | `hotplug.h` include, `allocproc()`에서 `hart_mask = 0` 초기화, `kfork()`에서 자식 `hart_mask = 0` 명시, `scheduler()`에 (a) loop 시작 지점 + (b) RUNNABLE scan 내부 두 곳에서 `hart_park_pending()` 체크 후 `enter_park()` (lock 보유 시 release 우선), (c) RUNNABLE 후보 선정 시 `p->hart_mask == 0 \|\| (p->hart_mask & (1 << r_tp()))` 필터 |
| `kernel/riscv.h`      | `MIE_MSIE` / `MIE_MTIE` / `MIE_MEIE` 매크로, `r_mscratch()` / `w_mscratch()`, `r_mtvec()` / `w_mtvec()` inline helper 추가 |

(`kernel/trap.c`는 별도 수정이 필요 없어 손대지 않음. timer interrupt 처리 후 yield → scheduler로 복귀하는 기존 흐름이 safe-point park 분기와 정합.)

### 5.2 테스트용 추가 (`user/`)

| 파일 | 용도 |
|---|---|
| `user/pintest.c`   | `hartpin()` 직접 검증 자동화 (mask 유효성, immediate yield, allowed hart 모두 offline 등) |
| `user/racetest.c`  | 두 자식이 hart 2를 두고 `hartoff(2)` / `harton(2)`을 200회씩 동시에 호출하는 race 시나리오 |
| `Makefile`         | `UPROGS`에 `_pintest`, `_racetest` 두 줄 추가 |

---

## 6. 한 줄 요약

`hartoff()`는 “MSI로 요청 
→ scheduler safe point에서 M-mode 진입 
→ `wfi` park”의 3단 흐름으로 안전하게 hart를 정지시키고, 
`harton()`은 `wfi`에 대기 중인 hart에 다시 MSI를 보내 깨워 scheduler에 복귀시킴. 
모든 상태 전이는 단일 lock으로 직렬화되며, scheduler는 항상 “online이고 process의 pin mask에 허용된 hart”에서만 RUNNABLE process를 실행함.
