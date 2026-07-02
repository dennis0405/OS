# PA4 Summary: Holy COW!

이 문서는 `README.md`의 과제 스펙과 `Lab4.pdf`의 랩 세션 자료를 바탕으로 PA4의 핵심 요구사항을 구현 관점에서 요약한 문서이다.

## Objective

PA4의 목표는 xv6의 virtual memory subsystem을 이해하고, `fork()`를 메모리 효율적으로 만들기 위해 Copy-on-Write(COW)를 구현하는 것이다.

COW는 여러 address space가 같은 physical page를 공유하다가, 어떤 프로세스가 해당 페이지에 write하려는 순간에만 private copy를 만드는 기법이다. 이 과제에서는 이를 두 단계로 구현한다.

1. User address-space data page에 대한 COW
2. Leaf L0 page-table page에 대한 COW-style sharing

최종 구현은 multi-hart 환경에서도 race-free, deadlock-free여야 하며, physical page와 user page-table page 모두 memory leak 없이 회수되어야 한다.

## Background

### RISC-V Sv39 paging

xv6는 RISC-V Sv39 paging을 사용한다.

- Page size: 4 KiB
- Virtual address: 39 bit
- Page table: L2, L1, L0의 3-level 구조
- 각 page-table page는 4 KiB이고 512개의 PTE를 가진다.
- Non-leaf PTE는 다음 level page table을 가리킨다.
- Leaf PTE는 physical data page와 permission bit를 가진다.

PTE의 RSW field, 즉 bit 9-8은 supervisor software가 자유롭게 사용할 수 있다. 
PA4에서는 이 bit 중 하나를 COW 표시용으로 재사용할 수 있다.

### Page fault

Page fault가 발생하면 RISC-V는 `scause`와 `stval`을 통해 원인을 제공한다.

- `scause == 12`: instruction page fault
- `scause == 13`: load page fault
- `scause == 15`: store page fault
- `stval`: fault를 일으킨 virtual address

COW write는 read-only로 바꿔 둔 COW page에 write하려 할 때 `store page fault`로 감지한다.

## Parts And Scores

| Part | 내용 | 점수 |
| --- | --- | ---: |
| Part 1 | `ptpages()` system call | 10 |
| Part 2 | COW for user address-space pages | 30 |
| Part 3 | COW for leaf L0 page-table pages | 50 |
| Part 4 | Design document | 10 |
| Bonus | Memory efficiency | 최대 10 |

## To-Do List

### Part 1: `ptpages()` system call

`kernel/syscall.h`에 system call number 41로 지정된 `ptpages(int level)`을 구현한다.

해야 할 일:

- `int ptpages[3]` 형태의 전역 counter를 유지한다.
- User page-table page가 allocate될 때 해당 level counter를 증가시킨다.
- User page-table page가 free될 때 해당 level counter를 감소시킨다.
- Kernel-only page-table page는 count하지 않는다.
- `level`이 0, 1, 2가 아니면 `-1`을 반환한다.

Level 의미:

| Argument | 의미 |
| --- | --- |
| `0` | L0 leaf page-table pages |
| `1` | L1 page-table pages |
| `2` | L2 root page-table pages |

이 counter는 Part 3에서 L0 page-table sharing이 실제로 page-table page 수를 줄이는지 확인하는 데 사용된다.

### Part 2: COW for user pages

목표는 `fork()` 시 parent의 user memory를 즉시 복사하지 않고 parent와 child가 같은 physical page를 공유하게 만드는 것이다.

`fork()`에서 해야 할 일:

- Parent의 valid, user-accessible, writable page를 찾는다.
- Child에는 같은 physical page를 같은 VA에 map한다.
- Parent와 child 양쪽 PTE에서 `PTE_W`를 clear한다.
- 양쪽 PTE에 software-defined COW bit를 set한다.
- 공유 physical page의 reference count를 증가시킨다.

COW로 표시하면 안 되는 page:

- 원래 read-only인 code page
- Trapframe page
- Trampoline page
- 그 외 special kernel-related mapping

Page fault handler에서 해야 할 일:

- Store page fault인지 확인한다.
- Faulting VA가 valid COW mapping인지 확인한다.
- 새 physical page를 allocate한다.
- 기존 physical page 내용을 새 page로 copy한다.
- Faulting process의 PTE만 새 page를 가리키도록 바꾼다.
- 새 PTE에는 write permission을 복구하고 COW bit를 clear한다.
- 기존 physical page의 reference count를 감소시킨다.
- Valid PTE를 바꾼 뒤 user mode로 돌아가기 전에 필요한 TLB flush, 예를 들어 `sfence_vma()`, 를 수행한다.

핵심 invariant:

- Shared physical page는 마지막 reference가 사라질 때만 free되어야 한다.
- Read-only page는 COW page로 오인하면 안 된다.
- 한 process의 write fault 해결이 다른 process의 address space를 깨뜨리면 안 된다.

### Part 3: COW for L0 page-table pages

목표는 `fork()` 시 data page뿐 아니라 L0 page-table page 자체도 가능한 경우 parent와 child가 공유하도록 만드는 것이다.

배경:

- L0 page-table page 하나는 512개 PTE를 가진다.
- L0 하나는 최대 2 MiB virtual address range를 표현한다.
- 큰 address space나 sparse address space를 가진 process가 반복적으로 fork될 때 L0 page-table page sharing은 memory overhead를 크게 줄인다.

`fork()`에서 해야 할 일:

- Child가 parent의 L0 page-table page를 공유할 수 있으면 새 L0를 만들지 않고 같은 L0를 참조하게 한다.
- L0 page-table page 자체에 대한 reference count를 유지한다.
- L0 내부 PTE가 가리키는 user data page는 Part 2의 COW 규칙을 그대로 따른다.

중요한 제약:

- Shared L0 page table 안의 PTE를 직접 수정하면 안 된다.
- 어떤 kernel path가 user PTE를 수정해야 하고, 그 PTE가 shared L0 안에 있다면 먼저 current process용 private L0 copy를 만들어야 한다.
- L0를 private copy해도 data page까지 copy되는 것은 아니다. L0 copy는 PTE 배열만 복사한다.

L0 copy가 필요한 상황의 예:

- COW store fault를 처리하면서 faulting PTE를 수정해야 할 때
- Stack, heap, lazy allocation, unmap 등 user PTE를 수정하는 kernel path
- Shared L0에 속한 특정 mapping의 permission이나 physical address를 바꿔야 할 때

핵심 invariant:

- Page-table page sharing과 physical data page sharing은 별개의 reference-counting 대상이다.
- Private L0라고 해서 그 안의 data pages가 private이라는 뜻은 아니다.
- Part 3 구현은 Part 2의 data page COW correctness를 유지해야 한다.

### Part 4: Design document

최종 제출에는 단일 PDF design document가 필요하다.

포함해야 할 내용:

- 새 data structure 또는 기존 structure 변경 사항
- Physical page와 L0 page-table page reference count 유지 방식
- Part 2와 Part 3의 `fork()` algorithm
- Trap handler가 COW page fault를 해결하는 방식
- Shared L0를 언제 private copy하는지
- 영향을 받는 system call 또는 kernel path와 그 이유
- 고려한 corner case와 대응 전략
- Time/space efficiency 최적화
- 작성한 test case와 validation 방식
- 구현 중 가장 시간이 오래 걸린 부분과 이유

## Correctness Requirements

### Multi-hart correctness

Part 2와 Part 3은 multi-hart 설정에서도 동작해야 한다.

주의할 동시성 상황:

- 여러 hart에서 동시에 COW page fault가 발생하는 경우
- Fork와 exit이 동시에 page/reference count를 건드리는 경우
- Address-space modification과 page-table free가 겹치는 경우
- Shared L0 page table을 여러 process가 동시에 private copy하려는 경우

필요한 성질:

- Shared state는 lock으로 일관되게 보호한다.
- Race-free여야 한다.
- Deadlock-free여야 한다.
- Double free가 없어야 한다.
- Error path와 rollback path에서도 leak이 없어야 한다.

### Leak detection

Skeleton code는 `freemem` counter를 제공한다.

- `kalloc()` 성공 시 `freemem` 감소
- 대응되는 `kfree()` 시 `freemem` 증가
- 이 accounting logic은 수정하지 않는다.

User program 실행 후 다시 `sh`로 돌아왔을 때 다음 값이 실행 전과 같아야 한다.

- `freemem`
- `ptpages[0]`
- `ptpages[1]`
- `ptpages[2]`

xv6 console에서 `ctrl+p` (`^p`)를 누르면 현재 값을 확인할 수 있다.

Full credit 기준:

- Multi-hart configuration, 예를 들어 `Makefile`에서 `CPUS > 1`, 에서 통과
- `$ usertests -q` 통과
- `freemem` leak 없음
- `ptpages[]` leak 없음

## Testing Guide

기본적으로 확인해야 할 테스트:

- `ptpages(0)`, `ptpages(1)`, `ptpages(2)`가 정상 값을 반환하는지
- 잘못된 level에 대해 `ptpages()`가 `-1`을 반환하는지
- `fork()` 후 read-only sharing은 write 없이 유지되는지
- Child write 시 child만 private copy를 얻고 parent data는 보존되는지
- Parent write 시 parent만 private copy를 얻는지
- 여러 child가 같은 COW page를 동시에 write해도 reference count가 깨지지 않는지
- Exit/wait 이후 `freemem`과 `ptpages[]`가 원래 값으로 돌아오는지
- Lazy allocation, `sbrk`, `uvmunmap`, `copyout` 등 user PTE를 수정하는 kernel path가 shared L0를 안전하게 처리하는지
- Multi-hart에서 `usertests -q`가 통과하는지

Lab session의 `cowtest` 예시는 Part 3 효과를 확인하는 데 중요하다.

- Parent가 20 MiB heap을 채운다.
- Heap은 2 MiB boundary에 맞춰져 있고, 정확히 10개의 L0 page-table page를 사용한다.
- Parent가 10개의 child를 fork한다.
- 각 child는 10개의 2 MiB region마다 page 하나씩 write한다.
- Parent는 자기 heap이 변하지 않았는지 확인한다.
- 모든 child가 exit하고 counter가 원래 상태로 돌아와야 한다.

`cowtest`에서 기대되는 큰 흐름:

- Parent heap population: data page와 L0 page-table page 증가
- Fork: heap data page와 heap L0 page-table page가 공유됨
- Child write: L0 private copy와 heap data page private copy가 필요함
- Parent read: read는 COW를 유발하지 않음
- Child exit: private page, page table, COW page가 회수되고 counter가 복구됨

## Implementation Hints From Lab

수정 대상은 기본적으로 `./kernel` 아래 파일로 제한된다. Lab 자료는 다음 파일을 주요 수정 후보로 제시한다.

- `kernel/riscv.h`
- `kernel/kalloc.c`
- `kernel/vm.c`
- `kernel/proc.c`

추가 힌트:

- RSW field, 즉 PTE bit 9-8, 중 하나를 COW bit로 사용할 수 있다.
- Valid PTE를 수정한 뒤 user mode로 돌아가기 전 `sfence_vma()`를 호출해야 한다.
- Part 2 grading은 `-DPART2`로 수행될 수 있으므로 Part 2 전용 코드는 `#ifdef PART2 ... #endif`로 감싸는 방식을 고려한다.
- Part 3 grading은 `-DPART3`로 수행될 수 있다.

## Logistics

제출 정보:

- Due: 2026-05-31 11:59 PM, Sunday
- `make submit`이 `xv6-pa4-{STUDENTID}.tar.gz`를 생성한다.
- Design document PDF도 서버에 업로드해야 한다.
- 최대 30회 제출 가능하다.
- `FINAL`로 표시된 version만 채점된다.
- Late penalty: 하루당 25% 감점

Q&A:

- 과제 관련 질문은 GitHub issue에 올린다.
- URL: `https://github.com/snu-csl/os-pa4/issues`
- Code는 업로드하지 않는다.

## Bonus: Memory Efficiency

Bonus는 COW metadata와 page-table management에 사용한 kernel memory가 얼마나 적은지로 평가된다.

평가에 반영되는 값:

- Initial `sh` process가 시작할 때의 `freemem`
- Part 3 stress benchmark 실행 중 관찰되는 minimum `freemem`

점수:

- Top 10% eligible submissions: +10%
- Next 10%: +5%

즉, boot 시점에만 memory를 적게 쓰는 것처럼 보이고 benchmark 중 metadata를 많이 allocate하는 방식은 불리할 수 있다.
