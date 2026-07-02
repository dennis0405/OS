# PA4 Design Document: Holy COW!

## 0. 구현 범위 요약

이 문서는 PA4 구현을 기준으로 작성한 최종 Design Document이다.
구현은 `[Part 1]`, `[Part 2]`, `[Part3]`, `[Bonus]` 단계로 나누어 진행했다.

- `[Part 1]`: `ptpages(level)` system call을 추가하고, user address space가 사용하는 L2/L1/L0 page-table page 수를 추적한다.
- `[Part 2]`: `fork()`에서 user data page를 eager copy하지 않고 Copy-on-Write(COW)로 공유한다.
- `[Part3]`: user data page뿐 아니라 leaf page-table page인 L0 page table도 parent와 child가 공유하도록 확장한다.
- `[Bonus]`: 다음 memory optimization들을 추가했다.
  - `uint8` 기반 lazy paged refcount metadata로 reference count metadata overhead를 줄였다.
  - COW fault path에서 validation-before-copy 순서를 적용해 불필요한 L0 page table copy를 피했다.
  - `uvmunmap_range()`에서도 validation-before-copy 순서를 적용해 sparse unmap에서 불필요한 L0 page table copy를 피했다.
  - trapframe page를 slot 단위 pool로 packing해 process당 trapframe physical page 낭비를 줄였다.
  - pipe object를 page 단위 pool로 packing해 pipe당 physical page 낭비를 줄였다.
  - virtio queue의 descriptor table, available ring, used ring을 한 page에 packing해 boot-time queue page 사용량을 줄였다.
  - kernel stack을 process slot마다 boot-time에 미리 할당하지 않고, active process에 대해서만 lazy하게 할당/해제한다.
  - kernel direct map과 PLIC의 aligned 구간을 2 MiB superpage로 매핑해 kernel page-table page 사용량을 줄였다.
  - trapframe/trampoline mapping을 담는 최상단 L1/L0 page-table branch를 trapframe physical page 단위로 공유한다.
  - `sbrk()` shrink 이후 비어 있는 L0/L1 page-table page를 prune해 사용하지 않는 page-table memory를 반환한다.

전체 설계의 핵심 원칙은 두 가지이다.
첫째, shared physical data page와 shared L0 page-table page를 같은 physical reference count framework로 안전하게 관리한다.
둘째, shared L0 page table 내부의 PTE를 수정하기 전에는 반드시 해당 process만 사용하는 private L0 page table을 확보한다.

## 1. New Data Structures

### 1.1 Software-defined PTE bits

RISC-V Sv39 PTE의 RSW field(bit 9-8)는 supervisor software가 사용할 수 있다. 이 구현에서는 다음 두 bit를 추가했다.

```c
#if defined(PART2) || defined(PART3)
#define PTE_COW (1L << 8)
#endif
#ifdef PART3
#define PTE_L0COW (1L << 9)
#endif
```

`PTE_COW`는 leaf PTE에만 사용한다. 이 bit가 set되어 있으면 해당 user data page는 COW 상태이고, hardware 관점에서는 writable하지 않다.
따라서 해당 page에 user-mode store가 발생하면 store page fault가 발생하고, kernel이 COW 여부를 확인한 뒤 private page를 만든다.

`PTE_L0COW`는 L0 page-table page를 가리키는 non-leaf L1 PTE에 사용한다. 이 bit가 set되어 있으면 그 L1 PTE 아래의 L0 page-table page가 다른 address space와 공유될 수 있다.
이 경우 leaf PTE를 직접 수정하면 여러 process의 address space가 동시에 바뀌므로, 수정 전에 L0 page table을 private copy해야 한다.

Bonus의 trapframe/trampoline top-branch sharing에서는 같은 bit를 L2 root PTE에도 special marker로 사용한다.
이 경우에도 `PTE_R`, `PTE_W`, `PTE_X`는 set하지 않으므로 hardware와 `walk()` 관점에서는 non-leaf PTE이다.
차이는 해당 L2 PTE가 일반 private L1 page table이 아니라 `traptoptable`이 reference count로 관리하는 shared top branch를 가리킨다는 점이다.

### 1.2 Physical page reference count

Part 2 이후에는 하나의 physical page를 여러 PTE가 참조할 수 있다. 이 physical page는 user data page일 수도 있고, Part 3에서는 L0 page-table page일 수도 있다.
이를 관리하기 위해 allocator에 reference count table을 추가했다.
최종 구현에서는 전체 physical memory에 대한 refcount array를 boot 시점에 모두 잡아두지 않고, 필요한 refcount metadata page만 동적으로 할당한다.

```c
#define NPHYSPAGES ((PHYSTOP - KERNBASE) / PGSIZE)
#define REFCNT_PER_PAGE PGSIZE
#define NREFPAGES ((NPHYSPAGES + REFCNT_PER_PAGE - 1) / REFCNT_PER_PAGE)

struct {
  struct spinlock lock;
  uint8 *pages[NREFPAGES];
  uint16 used[NREFPAGES];
} pref;
```

`NPHYSPAGES`는 allocator가 관리하는 physical page 수이다. 현재 xv6 설정에서는 `PHYSTOP - KERNBASE`가 128 MiB이고 page size가 4 KiB이므로 32768개 page를 관리한다.

`REFCNT_PER_PAGE`는 refcount metadata page 하나가 담을 수 있는 one-byte counter 수이다. counter 하나가 `uint8`이므로 4 KiB metadata page 하나는 4096개의 counter를 담는다.
이는 physical memory 16 MiB 범위에 대한 refcount를 표현한다. (4096개의 page에 대한 refcnt 관리)

`NREFPAGES`는 전체 physical page를 cover하기 위해 필요한 refcount metadata page의 최대 개수이다.
현재 설정에서는 `ceil(32768 / 4096) = 8`이다.

따라서 최종 구조는 다음과 같은 2-level table이다.

```text
pref.pages[0] -> physical page index 0..4095의 refcount
pref.pages[1] -> physical page index 4096..8191의 refcount
...
pref.pages[7] -> physical page index 28672..32767의 refcount
```

`pref.pages[i] == 0`이면 해당 16 MiB physical range에는 현재 allocated page가 없고, 그 range의 refcount들은 개념적으로 모두 0이다.
`used[i]`는 `pages[i]` 안에서 현재 non-zero refcount slot이 몇 개인지를 저장한다.
`used[i]`가 0이 되면 metadata page 자체도 `kfree_raw()`로 freelist에 돌려준다.

제공되는 helper는 다음과 같다.

```c
void refinit(void);
void refinc(uint64 pa);
int refdec(uint64 pa);
int refget(uint64 pa);
```

기본 규칙은 다음과 같다.

- `kalloc()`이 반환한 page의 reference count는 1이다.
- `kalloc()`은 먼저 `kalloc_raw()`로 physical page를 freelist에서 꺼낸 뒤, `refset1()`으로 해당 page의 refcount slot을 만든다.
- 해당 physical range의 refcount metadata page가 아직 없으면 `refslot(..., alloc=1)`이 metadata page를 lazy하게 할당한다.
- 어떤 physical page를 새 PTE가 추가로 참조하면 `refinc(pa)`를 호출한다.
- mapping 또는 page-table reference가 사라질 때는 `refdec(pa)` 또는 `kfree(pa)` 경로를 통해 count를 감소시킨다.
- `kfree()`는 감소 결과가 0일 때만 page를 freelist에 넣는다.
- `refdec()` 결과 해당 metadata page의 `used[]`가 0이 되면, refcount metadata page도 freelist에 반환한다.
- allocator initialization 중 `freerange()`는 refcount metadata를 만들지 않고 `kfree_raw()`로 free page를 바로 freelist에 넣는다.

`pref.lock`은 여러 hart가 동시에 fork, exit, COW fault, unmap을 수행해도 reference count update가 atomic하게 보이도록 한다.

### 1.3 User page-table page counters

Part 1에서는 user page-table page 수를 세기 위해 다음 전역 counter와 lock을 사용한다.

```c
struct spinlock ptlock;
int ptpages[3];
```

각 index의 의미는 다음과 같다.

| Index | 의미 |
| --- | --- |
| `ptpages[0]` | 현재 allocate된 user L0 page-table page 수 |
| `ptpages[1]` | 현재 allocate된 user L1 page-table page 수 |
| `ptpages[2]` | 현재 allocate된 user L2 root page-table page 수 |

counter는 `ptpageinc(level)`과 `ptpagedec(level)`을 통해 lock으로 보호한다. kernel-only page table은 count하지 않기 위해 `walk()`에서 allocation이 발생했을 때 root page table이 `kernel_pagetable`인지 확인한다.
user root page table은 `uvmcreate()`에서 생성되므로 `ptpages[2]`를 증가시키고, `freewalk()`가 page-table page를 실제로 free할 때 해당 level counter를 감소시킨다.

Part 3에서 L0 page table을 공유할 때 `ptpages[0]`은 증가하지 않는다. 이 counter는 "L0를 참조하는 address space 수"가 아니라 "실제로 allocate된 L0 page-table page 수"를 의미하기 때문이다.
shared L0의 마지막 reference가 사라져 physical L0 page가 free될 때만 `ptpages[0]`을 감소시킨다.

### 1.4 Part 3 helper state

Part 3의 L0 sharing에는 별도 lock과 helper가 필요하다.

```c
struct spinlock cowlock;
#define L0SPAN (512 * PGSIZE)
```

`L0SPAN`은 하나의 L0 page table이 cover하는 virtual address range이다. Sv39에서 L0 page table 하나는 512개의 PTE를 가지므로 총 512 * 4096 bytes, 즉 2 MiB를 cover한다.

주요 helper는 다음과 같다.

| Helper | 역할 |
| --- | --- |
| `walk_l1(pagetable, va, alloc)` | `va`를 담당하는 L1 PTE까지 walk한다. child의 L1 page가 필요하면 allocate할 수 있다. |
| `l0isshared(pagetable, va)` | 해당 VA의 L0 page table이 `PTE_L0COW` 상태인지 확인한다. |
| `releasel0_locked(pa)` | `cowlock`을 잡은 상태에서 shared L0 reference를 하나 release한다. 마지막 reference면 `ptpages[0]`을 감소시키고 page를 free한다. |
| `ensure_private_l0(pagetable, va)` | leaf PTE 수정 전 해당 L0가 private인지 보장한다. shared이면 새 L0를 allocate하고 512개 PTE를 copy한다. |
| `uvmunmap_range(..., teardown)` | normal unmap과 process teardown을 구분해 shared L0를 안전하게 처리한다. |

`cowlock`은 L1 PTE의 `PTE_L0COW` bit update, L0 page table copy, L0 page-table reference count 변경을 하나의 critical section으로 묶기 위해 사용한다.

### 1.5 Bonus trapframe slot pool

기본 xv6는 process마다 trapframe용 physical page를 하나씩 할당한다.
하지만 실제 `struct trapframe` 크기는 4 KiB보다 훨씬 작다.
현재 구조체 크기는 288 bytes이므로 4 KiB page 하나에 14개의 trapframe을 넣을 수 있다.

Bonus 최종 구현에서는 trapframe을 page 단위로 하나씩 할당하지 않고, 다음 pool에서 slot 단위로 할당한다.

```c
#define TRAPFRAMES_PER_PAGE (PGSIZE / sizeof(struct trapframe))
#define TRAPFRAME_PAGES ((NPROC + TRAPFRAMES_PER_PAGE - 1) / TRAPFRAMES_PER_PAGE)
#define TRAPFRAME_SLOT_MASK ((1U << TRAPFRAMES_PER_PAGE) - 1)

struct {
  struct spinlock lock;
  char *pages[TRAPFRAME_PAGES];
  uint32 used[TRAPFRAME_PAGES];
} tfpool;
```

`pages[i]`는 trapframe slot들을 담는 physical page이고, `used[i]`는 해당 page 안에서 사용 중인 slot bitmap이다.
새 process가 만들어질 때 `trapframe_alloc()`은 빈 slot을 찾아 `p->trapframe`에 slot 주소를 저장한다.
process가 해제될 때 `trapframe_free()`는 slot bit를 clear하고, page 안의 모든 slot이 비면 해당 physical page를 freelist에 반환한다.

user page table에는 여전히 `TRAPFRAME` page 하나가 supervisor-only로 mapping된다.
다만 그 physical page 안에서 현재 process가 사용할 정확한 trapframe offset은 `sscratch` CSR에 저장한다.
따라서 trampoline code는 더 이상 고정 `TRAPFRAME` base만 사용하지 않고, `sscratch`에 저장된 trapframe slot VA를 사용해 register save/restore를 수행한다.

### 1.6 Bonus pipe object pool

기본 xv6의 `pipealloc()`은 pipe 하나마다 `kalloc()`으로 4 KiB physical page 하나를 할당한다.
하지만 `struct pipe`는 512-byte data buffer와 lock, read/write index, open flag만 포함하므로 한 page 전체를 독점할 만큼 크지 않다.
최종 구현에서는 여러 pipe object를 한 physical page 안의 slot으로 packing한다.

```c
#define MAXPIPES (NFILE / 2)
#define PIPES_PER_PAGE (PGSIZE / sizeof(struct pipe))
#define PIPE_POOL_PAGES ((MAXPIPES + PIPES_PER_PAGE - 1) / PIPES_PER_PAGE)

struct {
  struct spinlock lock;
  char *pages[PIPE_POOL_PAGES];
  uint64 used[PIPE_POOL_PAGES];
} pipepool;
```

`MAXPIPES`는 file table 크기에서 동시에 만들 수 있는 pipe 수의 상한을 잡기 위해 `NFILE / 2`로 정의했다.
pipe 하나는 read end와 write end 두 file object를 사용하기 때문이다.
`pages[i]`는 pipe slot들을 담는 physical page이고, `used[i]`는 해당 page 안의 slot 사용 bitmap이다.

pipe pool은 `pipeinit()`에서 lock을 초기화한다.
`pipealloc_slot()`은 기존 page 중 빈 slot을 찾고, 빈 slot이 없을 때만 새 physical page를 할당한다.
`pipefree_slot()`은 pipe pointer에서 page base와 slot index를 계산해 bitmap bit를 clear하고, page 안의 모든 slot이 비면 해당 physical page를 freelist에 반환한다.

### 1.7 Bonus kernel superpage mapping helpers

RISC-V Sv39에서 L1 leaf PTE 하나는 2 MiB virtual range를 매핑한다.
기존 `kvmmap()`은 kernel direct map과 PLIC처럼 대부분 2 MiB aligned인 큰 range도 모두 4 KiB 단위의 L0 leaf PTE로 매핑했다.
이 방식은 kernel page table 전용 L0 page-table page를 많이 소비한다.

최종 구현에서는 kernel page table boot mapping에만 다음 상수를 사용한다.

```c
#define SUPERPGSIZE (512 * PGSIZE)
```

`SUPERPGSIZE`는 하나의 L1 PTE가 cover하는 512개의 4 KiB page, 즉 2 MiB를 의미한다.
이를 설치하기 위해 kernel page table 전용 helper 두 개를 추가했다.

| Helper | 역할 |
| --- | --- |
| `kvmwalk_l1(kpgtbl, va, alloc)` | L2 root에서 `va`의 L1 PTE까지 walk한다. 중간 L2 PTE가 leaf이면 page-table page로 따라가지 않고 panic한다. |
| `kvmmap_superpage(kpgtbl, va, pa, perm)` | `va`와 `pa`가 2 MiB aligned인지 확인한 뒤 L1 leaf PTE를 설치한다. |

이 helper들은 kernel boot mapping에만 사용한다.
user page table, user COW, shared L0 page table에는 2 MiB leaf mapping을 만들지 않는다.
따라서 Part 2/Part 3의 user VM invariant와 직접 충돌하지 않는다.

### 1.8 Bonus virtio packed queue layout

기본 `virtio_disk_init()`은 virtio queue를 구성하는 descriptor table, available ring, used ring을 각각 `kalloc()`으로 한 page씩 할당했다.
하지만 xv6의 virtio queue size는 `NUM=8`이고, 세 구조체의 실제 크기를 모두 합쳐도 4 KiB page 하나에 충분히 들어간다.

최종 구현에서는 세 queue structure를 하나의 page에 순서대로 배치한다.

```c
#define ALIGN_UP(x, a) (((x) + (a) - 1) & ~((a) - 1))
```

layout은 다음과 같다.

```text
queue page
  +0                         struct virtq_desc[NUM]
  +ALIGN_UP(..., 2)          struct virtq_avail
  +ALIGN_UP(..., 4)          struct virtq_used
```

`virtq_avail`은 2-byte field들로 구성되어 2-byte alignment를 맞추고, `virtq_used`는 `uint32` field를 포함하므로 4-byte alignment를 맞춘다.
배치가 끝난 뒤 `q - (uint64)queue > PGSIZE`를 검사해 queue size가 page 하나를 넘는 경우 panic하도록 했다.

### 1.9 Bonus lazy kernel stack allocation

기본 xv6는 boot 중 `proc_mapstacks()`에서 `NPROC`개 process slot 전체에 대해 kernel stack page를 미리 할당하고, 각 stack 아래에는 invalid guard page를 둔다.
`NPROC=64`이므로, 실제로 active process가 몇 개 없더라도 kernel stack만으로 64 physical pages를 선점한다.

최종 구현에서는 기존 `KSTACK(i)` virtual address layout과 guard page를 유지하되, physical stack page는 process slot이 실제로 사용될 때만 할당한다.
이를 위해 `procinit()`은 `p->kstack`을 0으로 초기화하고, `proc_mapstacks()`는 boot-time stack allocation을 하지 않는다.

kernel stack mapping을 해제하기 위해 kernel page table 전용 helper를 추가했다.

| Helper | 역할 |
| --- | --- |
| `kvmunmap(kpgtbl, va, do_free)` | kernel page table의 4 KiB leaf mapping을 제거하고, 필요하면 physical page를 `kfree()`한다. |

이 최적화는 direct-map stack으로 전환하지 않는다.
따라서 기존처럼 각 process stack 아래의 guard page가 unmapped 상태로 남고, stack overflow detection property를 유지한다.

### 1.10 Bonus trapframe/trampoline top page-table branch

trapframe slot packing을 적용하면 여러 process의 trapframe이 같은 physical page 안의 서로 다른 slot에 들어갈 수 있다.
하지만 user page table 관점에서는 각 process가 여전히 `TRAPFRAME`과 `TRAMPOLINE`을 mapping해야 하므로, 기존 구조에서는 process마다 이 top virtual range를 위한 L1/L0 page-table page가 따로 필요했다.

이를 줄이기 위해 최종 구현에서는 `TRAPFRAME`과 `TRAMPOLINE` mapping을 담는 최상단 page-table branch를 별도 table로 관리한다.

```c
#define TOPL0BASE (MAXVA - 512 * PGSIZE)

struct traptop {
  uint64 tfpa;
  pagetable_t l1;
  pagetable_t l0;
  int ref;
};

struct {
  struct spinlock lock;
  struct traptop entries[NPROC];
} traptoptable;
```

`tfpa`는 trapframe slot이 들어 있는 physical page base이다.
같은 `tfpa`를 사용하는 process들은 같은 `l1`과 `l0` page-table page를 공유한다.
해당 branch에는 supervisor-only `TRAPFRAME` mapping과 executable `TRAMPOLINE` mapping만 들어가며, root page table의 `PX(2, TRAMPOLINE)` PTE가 이 shared L1을 가리킨다.

`ref`는 그 shared top branch를 참조하는 process page table 수이다.
마지막 reference가 사라지면 `uvmunmap_traptop()`이 shared L0와 L1 page-table page를 반환하고, `ptpages[0]`, `ptpages[1]`도 함께 감소시킨다.

## 2. Algorithm Design

### 2.1 Part 1: `ptpages()` system call

`ptpages(level)`은 all user address spaces에서 현재 allocate된 page-table page 수를 level별로 반환한다. system call number는 spec에 따라 41을 사용한다.

`sys_ptpages()`의 동작은 단순하다.

1. `argint(0, &level)`로 argument를 읽는다.
2. `level < 0 || level > 2`이면 `-1`을 반환한다.
3. 정상 범위이면 `ptpages[level]`을 반환한다.

정확성은 syscall 자체보다 page-table allocation/free path의 accounting에 달려 있다.
user page-table page가 생성되는 경로는 `uvmcreate()`, `walk()`, Part 3의 `walk_l1()`, `ensure_private_l0()`이다.
user page-table page가 해제되는 경로는 `freewalk()`와 shared L0 전용 release path인 `releasel0_locked()`이다.

### 2.2 Physical reference count maintenance

Part 2와 Part 3 모두 같은 physical reference count table을 사용한다. 차이는 어떤 종류의 page가 공유되는지이다.

- Part 2: user data page가 여러 address space의 leaf PTE에서 공유된다.
- Part 3: user data page뿐 아니라 L0 page-table page도 여러 address space의 L1 PTE에서 공유된다.

reference count update 원칙은 다음과 같다.

- 새로운 physical page가 allocator에서 나올 때 count는 1이다.
- free page는 refcount metadata slot을 갖지 않아도 된다. 최종 구현에서는 physical page가 실제로 allocate될 때 해당 range의 metadata page를 lazy하게 만든다.
- `fork()`가 같은 physical page를 child에 추가로 map하면 count를 증가시킨다.
- `uvmunmap(..., do_free=1)`, `uvmfree()`, COW fault replacement, shared L0 release에서 기존 reference를 제거할 때 count를 감소시킨다.
- count가 0이 된 page만 allocator freelist에 돌아간다.
- 어떤 16 MiB physical range의 모든 page refcount가 0이 되면, 그 range를 담당하던 refcount metadata page도 freelist에 돌아간다.

이 방식 덕분에 parent, child 중 하나가 먼저 exit하거나 `sbrk()`로 memory를 줄여도 다른 process가 아직 참조하는 page는 free되지 않는다.

### 2.3 Part 2: `fork()`에서 user data page COW

기존 xv6의 `uvmcopy()`는 parent의 user memory를 child에 eager copy한다. Part 2에서는 `[0, sz)` 범위를 page 단위로 순회하면서 physical page를 copy하지 않고 같은 physical page를 child에 map한다.

각 valid leaf mapping에 대해 다음을 수행한다.

1. parent PTE를 `walk(old, va, 0)`로 찾는다.
2. PTE가 없거나 invalid이면 skip한다. 이 동작은 lazy allocation된 hole을 그대로 유지한다.
3. PTE가 writable이면 parent PTE에서 `PTE_W`를 clear하고 `PTE_COW`를 set한다.
4. physical page reference count를 증가시킨다.
5. child page table에는 같은 physical page를 같은 VA에 map한다.
6. child PTE permission은 parent와 동일하게 writable bit가 clear된 상태이고, 원래 writable page였다면 `PTE_COW`가 set된다.

read-only mapping은 `PTE_COW` 없이 read-only 상태로 공유한다. read-only text page는 write가 허용되면 안 되므로 COW 대상으로 바꾸지 않는다.

child mapping 도중 실패하면 이미 child에 설치한 mapping을 unmap하고 증가한 reference count를 되돌린다. parent PTE가 이미 COW로 demote된 상태는 그대로 둘 수 있다.
parent 입장에서는 이후 write 시 정상적인 COW fault path를 통해 writable page를 얻기 때문에 semantic correctness가 유지된다.

`uvmcopy()`가 parent PTE의 writable bit를 clear한 뒤에는 `sfence_vma()`를 호출한다.
parent hart의 TLB에 writable mapping이 남아 있으면 COW fault 없이 write가 통과할 수 있기 때문이다.

### 2.4 Part 2: COW page fault handling

`usertrap()`은 store page fault(`scause == 15`)를 lazy allocation보다 먼저 COW resolver로 보낸다.

```c
} else if(r_scause() == 15 && cowfault(p->pagetable, r_stval()) != 0){
  // copy-on-write store page fault resolved
} else if((r_scause() == 15 || r_scause() == 13) &&
          vmfault(...) != 0) {
  // lazy allocation
}
```

`cowfault(pagetable, va)`는 다음 순서로 fault를 해결한다.

1. fault VA가 현재 process size와 `MAXVA` 범위 안인지 확인한다.
2. VA를 page boundary로 round down한다.
3. PTE를 walk하고 valid, user, `PTE_COW` 조건을 확인한다.
4. Part 3 build에서는 이 validation이 통과한 뒤에만 `ensure_private_l0()`를 호출한다.
5. `ensure_private_l0()` 이후 PTE를 다시 walk하고 valid, user, `PTE_COW` 조건을 재확인한다.
6. old physical page의 refcount를 확인한다.
7. refcount가 1이면 copy가 필요 없으므로 PTE에서 `PTE_COW`를 clear하고 `PTE_W`를 set한다.
8. refcount가 2 이상이면 새 page를 allocate하고 old page 내용을 copy한 뒤, faulting process의 PTE만 새 page를 가리키도록 바꾼다.
9. old page reference count를 감소시킨다.
10. PTE 변경 후 `sfence_vma()`를 호출한다.

`PTE_COW`가 없는 read-only page에 write fault가 발생하면 genuine protection fault로 처리되어 process가 kill된다. 따라서 text page write 같은 잘못된 접근은 COW로 우회되지 않는다.

이 순서는 실제 COW mapping인지 확인한 뒤에만 L0 page table을 private copy한다.
따라서 read-only page write나 invalid write fault처럼 COW가 아닌 fault에서는 불필요한 L0 page-table allocation이 발생하지 않는다.

### 2.5 `copyout()`에서의 COW 처리

`copyout()`은 kernel이 user virtual address에 데이터를 쓰는 경로이다. 이 write는 user-mode instruction이 아니므로 hardware page fault만으로 COW를 처리할 수 없다.
예를 들어 `pipe`, `wait`, `fstat`, `exec` argument setup 등 여러 kernel path가 `copyout()`을 통해 user memory를 갱신한다.

따라서 `copyout()`은 target page에 write하기 전에 다음을 수행한다.

1. `walkaddr()`가 실패하면 기존 lazy allocation path인 `vmfault()`를 시도한다.
2. PTE를 다시 walk한다.
3. PTE에 `PTE_COW`가 있으면 `cowfault()`를 직접 호출한다.
4. COW 해결 후 PTE를 다시 확인하고 `PTE_W`가 없으면 read-only page write로 간주해 실패한다.
5. writable page가 확인된 뒤에만 `memmove()`로 데이터를 쓴다.

이 처리로 user-mode store와 kernel-mediated write가 같은 COW semantics를 갖는다.

### 2.6 Part 3: `fork()`에서 L0 page-table page 공유

Part 3의 목표는 child page table을 만들 때 L0 page-table page allocation을 줄이는 것이다. child는 여전히 자기 L2 root page와 필요한 L1 page를 가진다.
하지만 L1 PTE가 가리키는 L0 page-table page는 parent와 공유할 수 있다.

`uvmcopy()`는 `[0, PGROUNDUP(sz))`를 `L0SPAN` 단위로 순회한다. 각 2 MiB range에 대해 `uvmcopy_share_l0(old, new, l0base, end)`를 먼저 시도한다.

L0 sharing 성공 조건은 다음과 같다.

- parent의 해당 L1 PTE가 valid non-leaf PTE이다.
- child의 해당 L1 PTE가 아직 비어 있다.
- 해당 L0가 trapframe/trampoline을 포함할 수 있는 top range가 아니다.
- requested `end` 이후에도 valid PTE가 남아 있어 partial sharing 때문에 child가 parent의 size 밖 mapping을 보게 되는 상황이 없다.

sharing이 가능하면 다음 순서로 처리한다.

1. shared L0 안의 valid leaf PTE들을 순회한다.
2. writable data PTE는 `PTE_W`를 clear하고 `PTE_COW`를 set한다.
3. 각 referenced physical data page의 refcount를 증가시킨다.
4. L0 page-table page 자체의 refcount를 증가시킨다.
5. parent와 child의 L1 PTE를 모두 같은 L0 physical page를 가리키도록 설정한다.
6. 두 L1 PTE 모두에 `PTE_L0COW`를 set한다.

L0 sharing이 unsafe하거나 불가능하면 `uvmcopy_one_page()`로 fallback한다.
fallback path는 Part 2와 같은 page-by-page COW mapping을 만들되, parent PTE를 수정해야 할 때는 먼저 `ensure_private_l0(old, va)`를 호출한다.

### 2.7 Shared L0 수정 전 private copy

Part 3에서 가장 중요한 invariant는 "shared L0 내부의 leaf PTE를 직접 수정하지 않는다"이다. 이 invariant를 지키기 위해 leaf PTE를 생성, 제거, 수정하는 경로는 `ensure_private_l0(pagetable, va)`를 호출한다.

`ensure_private_l0()`의 algorithm은 다음과 같다.

1. kernel page table이면 L0 sharing 대상이 아니므로 바로 성공한다.
2. `cowlock`을 획득한다.
3. `walk_l1()`로 VA를 담당하는 L1 PTE를 찾는다.
4. L1 PTE가 invalid이거나 `PTE_L0COW`가 없으면 이미 private이므로 성공한다.
5. shared L0 physical page의 refcount가 1이면 실제 공유자는 없으므로 L1 PTE에서 `PTE_L0COW`만 clear한다.
6. refcount가 2 이상이면 새 page를 allocate하고 기존 L0 4 KiB 전체를 copy한다.
7. 현재 process의 L1 PTE를 새 L0 page로 바꾸고 `PTE_L0COW`를 clear한다.
8. 새 L0 page가 생겼으므로 `ptpages[0]`을 증가시킨다.
9. old L0 reference를 `releasel0_locked()`로 release한다.
10. `cowlock`을 release하고 `sfence_vma()`를 호출한다.

이 함수가 성공하면 caller는 해당 VA의 leaf PTE를 안전하게 수정할 수 있다.

### 2.8 Unmap, exit, freewalk 처리

Part 3에서는 unmap에도 두 가지 상황이 있다.

normal unmap은 현재 process의 mapping만 제거해야 한다. 따라서 해당 mapping이 shared L0 안에 있으면 먼저 `ensure_private_l0()`로 L0를 private copy한 뒤 leaf PTE를 0으로 지운다.
이 경로는 `sbrk()` shrink, `uvmunmap()`, `uvmdealloc()` 등에서 사용된다.

process teardown은 address space 전체가 사라지는 상황이다. 이때 shared L0를 private copy한 뒤 PTE를 지우는 것은 불필요하고 오히려 메모리를 낭비한다.
그래서 `uvmunmap_range(..., teardown=1)`은 shared L0 안의 data page reference count는 감소시키되 shared L0의 PTE 내용은 지우지 않는다.
이후 `freewalk()`가 L1 PTE의 `PTE_L0COW`를 보고 shared L0 reference를 release한다.

`freewalk()`는 shared L0를 만나면 재귀적으로 L0 내부를 free하지 않는다. shared L0는 다른 process가 아직 사용할 수 있기 때문이다.
대신 `releasel0_locked()`를 호출해 L0 page-table page reference count만 하나 줄이고, 마지막 reference일 때만 실제 page를 free한다.

### 2.9 Bonus: trapframe slot packing

기본 구조에서는 `allocproc()`가 `kalloc()`으로 trapframe page 하나를 할당하고, `proc_pagetable()`이 그 page를 `TRAPFRAME` VA에 mapping한다.
이 방식은 process 수가 늘어날수록 trapframe만으로 process당 1 page를 사용한다.

최종 Bonus 구현에서는 다음 순서로 trapframe을 관리한다.

1. `allocproc()`는 `kalloc()`을 직접 호출하지 않고 `trapframe_alloc()`으로 trapframe slot을 얻는다.
2. `trapframe_alloc()`은 `tfpool`에서 빈 slot을 찾는다. 비어 있는 trapframe page가 없으면 새 physical page를 하나 할당한다.
3. `p->trapframe`에는 physical page base가 아니라 slot의 kernel direct-map address가 저장된다.
4. `proc_pagetable()`은 `PGROUNDDOWN((uint64)p->trapframe)`을 `TRAPFRAME` VA에 mapping한다.
5. `prepare_return()`은 현재 process의 slot offset을 반영한 `TRAPFRAME + offset` 값을 `sscratch`에 저장한다.
6. `trampoline.S`의 `uservec`는 trap 진입 시 `csrrw a0, sscratch, a0`로 user `a0`와 trapframe slot VA를 교환한다.
7. 이후 register save/restore는 고정 `TRAPFRAME`이 아니라 `sscratch`에서 전달된 slot VA 기준으로 수행된다.
8. `freeproc()`는 `trapframe_free()`로 slot을 반환하고, page 안의 모든 slot이 비면 trapframe physical page도 free한다.

이 구조는 user가 접근할 수 없는 supervisor-only mapping을 유지하므로 user address space 관점의 보호 속성은 기존과 같다.
차이는 process마다 trapframe physical page 하나를 독점하지 않는다는 점이다.

### 2.10 Bonus: pipe object pooling

`pipealloc()`의 외부 interface는 그대로 유지했다.
두 file object를 `filealloc()`으로 얻은 뒤 pipe object만 `kalloc()` 대신 `pipealloc_slot()`에서 얻는다.
slot을 받은 뒤에는 기존과 동일하게 `readopen`, `writeopen`, `nread`, `nwrite`를 초기화하고, 해당 pipe object의 lock을 `initlock(&pi->lock, "pipe")`로 초기화한다.

allocation 중간에 실패하면 기존 rollback 순서와 같이 이미 얻은 pipe slot은 `pipefree_slot()`으로 반환하고, file object는 `fileclose()`로 반환한다.
따라서 file allocation failure와 pipe allocation failure 모두 leak 없이 처리된다.

`pipeclose()`는 read end와 write end가 모두 닫힌 시점에만 pipe object를 반환한다.
기존에는 이때 `kfree((char*)pi)`를 호출했지만, 최종 구현에서는 `pipefree_slot(pi)`를 호출한다.
`pipefree_slot()`은 pool bitmap을 갱신한 뒤, 해당 pool page 안에 live pipe가 하나도 없으면 physical page 자체를 `kfree()`한다.

pool metadata의 lock인 `pipepool.lock`은 slot bitmap과 `pages[]` update만 보호한다.
pipe 내부의 read/write buffer state는 기존처럼 pipe object별 `pi->lock`이 보호한다.
따라서 pipe I/O fast path의 synchronization model은 바뀌지 않는다.

### 2.11 Bonus: kernel direct map 2 MiB superpage

`kvmmake()`가 만드는 kernel page table에는 device MMIO, PLIC, kernel text, kernel data/RAM direct map, trampoline, kernel stack mapping이 들어간다.
이 중 UART, VIRTIO, trampoline, kernel stack은 4 KiB 단위 mapping이 자연스럽다.
반면 PLIC range와 `KERNBASE..PHYSTOP` 대부분은 virtual address와 physical address가 모두 2 MiB aligned이고, size도 2 MiB 단위로 길게 이어진다.

최종 `kvmmap()`은 range를 앞에서부터 순회하면서 다음 조건을 만족하는 구간은 L1 leaf PTE로 매핑한다.

1. current VA가 `SUPERPGSIZE` aligned이다.
2. current PA가 `SUPERPGSIZE` aligned이다.
3. 남은 size가 `SUPERPGSIZE` 이상이다.

조건을 만족하면 `kvmmap_superpage()`로 2 MiB mapping을 하나 설치하고, 그렇지 않은 앞/뒤 조각은 기존처럼 `mappages(..., PGSIZE, ...)`로 4 KiB mapping한다.
따라서 kernel text처럼 `etext` 경계 때문에 끝부분이 2 MiB aligned가 아니거나, trampoline처럼 작은 mapping인 경우에도 같은 `kvmmap()` interface를 사용할 수 있다.

일반 `walk()`도 상위 level에서 `PTE_R`, `PTE_W`, `PTE_X`가 set된 leaf PTE를 만나면 그 PTE가 가리키는 physical page를 하위 page-table page로 해석하지 않고 실패를 반환하도록 바꿨다.
이는 kernel direct map의 L1 leaf PTE를 기존 L0 page-table page처럼 따라가면 잘못된 memory access가 발생할 수 있기 때문이다.

이 최적화는 kernel page table 전용이다.
user page table에는 superpage leaf를 만들지 않으므로 COW page fault, `copyout()`, shared L0 privatization, `uvmunmap()`의 user PTE 처리 규칙은 그대로 유지된다.

### 2.12 Bonus: virtio queue ring packing

`virtio_disk_init()`의 외부 동작은 유지했다.
device feature negotiation과 queue size 확인을 마친 뒤, queue memory만 기존 세 page allocation에서 one-page packed allocation으로 바꾸었다.

기존 구현은 다음 세 allocation을 수행했다.

```c
disk.desc = kalloc();
disk.avail = kalloc();
disk.used = kalloc();
```

최종 구현은 page 하나를 할당하고, 그 page 안에서 `disk.desc`, `disk.avail`, `disk.used` pointer를 계산한다.
이후 MMIO register에 넘기는 값은 기존과 동일하게 각 structure의 physical address이다.
xv6 kernel direct map에서는 `kalloc()`이 반환한 kernel virtual address와 physical address가 direct-mapped 관계이므로, 기존 코드처럼 pointer 값을 `uint64`로 써도 device가 접근할 수 있는 address가 된다.

available ring과 used ring은 virtio spec상 alignment 요구가 있으므로 `ALIGN_UP()`으로 각각 2-byte, 4-byte boundary에 맞춘다.
마지막에 전체 layout이 `PGSIZE`를 넘지 않는지 확인해 `NUM`이나 구조체 정의가 바뀌었을 때 조용히 memory를 침범하지 않도록 했다.

### 2.13 Bonus: lazy kernel stack allocation

`proc_mapstacks()`는 더 이상 `NPROC`개 stack page를 boot-time에 할당하지 않는다.
대신 `allocproc()`이 UNUSED process slot을 USED로 바꾼 직후 다음 순서로 kernel stack을 준비한다.

1. `kalloc()`으로 stack physical page 하나를 얻는다.
2. `p->kstack = KSTACK(p - proc)`로 기존 per-slot stack VA를 설정한다.
3. `mappages(kernel_pagetable, p->kstack, PGSIZE, pa, PTE_R | PTE_W)`로 shared kernel page table에 stack page를 map한다.
4. mapping 변경 후 `sfence_vma()`를 수행한다.

process가 완전히 free될 때는 `freeproc()`이 `kvmunmap(kernel_pagetable, p->kstack, 1)`으로 stack mapping을 제거하고 physical page를 반환한다.
`p->kstack`은 다시 0으로 초기화한다.

이 방식은 기존 `KSTACK()` address layout을 유지하므로 stack 아래의 guard page는 계속 unmapped 상태로 남는다.
단, shared kernel page table의 mapping을 재사용하므로 stale TLB가 문제가 될 수 있다.
이를 완화하기 위해 `kvmunmap()`은 PTE 제거 직후 `sfence_vma()`를 수행하고, scheduler는 process의 kernel stack으로 `swtch()`하기 직전에 local `sfence_vma()`를 한 번 더 수행한다.

### 2.14 Bonus: trapframe/trampoline top branch sharing

`proc_pagetable()`은 PART3 build에서 `TRAMPOLINE`과 `TRAPFRAME`을 각각 `mappages()`로 설치하지 않는다.
대신 `uvmmap_traptop(pagetable, PGROUNDDOWN((uint64)p->trapframe))`를 호출한다.

`uvmmap_traptop()`의 동작은 다음과 같다.

1. `trapframepa`가 page-aligned인지 확인한다.
2. `traptoptable`에서 같은 `tfpa`를 가진 live entry를 찾는다.
3. 이미 존재하면 해당 entry의 `ref`를 증가시키고, process root의 top PTE가 기존 shared L1을 가리키게 한다.
4. 없으면 새 L1/L0 page-table page를 하나씩 할당하고, L0에 `TRAPFRAME`과 `TRAMPOLINE` leaf mapping을 설치한다.
5. root PTE에는 `PTE_V | PTE_L0COW`를 set해 이 top branch가 shared 관리 대상임을 표시한다.

process가 해제될 때는 `proc_freepagetable()`이 먼저 `uvmunmap_traptop()`을 호출한다.
shared top branch이면 reference count만 감소시키고, 마지막 reference일 때 L1/L0 page-table page를 실제로 free한다.
shared top branch가 아니라 이미 private화된 상태이면 기존처럼 `TRAMPOLINE`, `TRAPFRAME` mapping을 `uvmunmap()`으로 제거한다.

이 최적화에서 중요한 corner case는 `lazy_sbrk`이다.
`TRAPFRAME` 바로 아래의 user VA는 같은 top L0 page table 안에 들어갈 수 있다.
만약 shared top L0에 user leaf PTE를 그대로 추가하면, process exit에서 shared top branch만 release되고 그 user page가 free되지 않는 leak이 생긴다.
따라서 `mappages()`는 user page를 `[TOPL0BASE, TRAPFRAME)` 범위에 map하려 할 때 먼저 `uvmprivate_traptop()`을 호출한다.
이 함수는 reference count가 1이면 marker만 제거해 private branch로 전환하고, reference count가 2 이상이면 L1/L0를 copy한 뒤 현재 process root가 private copy를 가리키게 한다.

`freeproc()`도 page table을 trapframe slot보다 먼저 해제한다.
그래야 shared top branch가 아직 `TRAPFRAME` mapping으로 참조하고 있는 physical trapframe page를 먼저 pool에 반환하지 않는다.

### 2.15 Bonus: empty page-table pruning after dealloc

`uvmdealloc()`은 heap shrink 시 leaf mapping을 제거하지만, 기존 xv6 구조에서는 그 결과 L0 또는 L1 page-table page가 완전히 비어도 page table 자체는 process exit까지 남아 있을 수 있다.
최종 구현은 `uvmunmap()`으로 shrink range의 leaf PTE를 제거한 뒤 `uvmprune_range()`를 호출한다.

`uvmprune_range()`는 shrink된 virtual range를 L0 span 단위로 순회하면서 다음을 수행한다.

1. 해당 L2/L1 PTE가 valid한 non-leaf인지 확인한다.
2. L0 page table이 완전히 비어 있으면 L1 PTE를 clear하고 L0 page-table page를 반환한다.
3. 그 결과 L1 page table도 완전히 비었으면 L2 PTE를 clear하고 L1 page-table page를 반환한다.
4. `TRAPFRAME` 이상의 special mapping range는 건드리지 않는다.
5. `PTE_L0COW`로 공유 중인 L0는 prune하지 않는다.

이 최적화는 COW semantics를 바꾸지 않는다.
실제 leaf mapping이 이미 제거된 뒤 비어 있는 page-table page만 반환하므로, user-visible mapping은 그대로 유지된다.

### 2.16 영향받은 kernel paths

Part 2와 Part 3 구현으로 수정되거나 의미가 바뀐 kernel path는 다음과 같다.

| Path | 변경 이유 |
| --- | --- |
| `kernel/riscv.h` | `PTE_COW`, `PTE_L0COW` software bit 정의 |
| `kernel/kalloc.c` | physical page reference count 유지, `kfree()`의 delayed free 구현 |
| `kernel/vm.c:kvmmap()` | kernel direct map과 PLIC의 aligned 구간을 2 MiB L1 leaf PTE로 매핑 |
| `kernel/vm.c:kvmwalk_l1()` / `kvmmap_superpage()` | kernel page table 전용 L1 leaf PTE 설치 |
| `kernel/vm.c:kvmunmap()` | lazy kernel stack mapping 제거와 physical stack page 반환 |
| `kernel/vm.c:walk()` | user L1/L0 page-table page allocation accounting, 상위 leaf PTE guard |
| `kernel/vm.c:uvmcreate()` | user L2 root page-table page accounting |
| `kernel/vm.c:mappages()` | leaf PTE 설치 전 Part 3 private L0와 top trap branch private 보장 |
| `kernel/vm.c:uvmcopy()` | Part 2 data COW, Part 3 L0 sharing 구현 |
| `kernel/vm.c:cowfault()` | store page fault와 `copyout()` COW 해결 |
| `kernel/vm.c:copyout()` | kernel-mediated write의 COW 처리 |
| `kernel/vm.c:uvmmap_traptop()` / `uvmunmap_traptop()` | trapframe/trampoline top page-table branch 공유와 release |
| `kernel/vm.c:uvmprune_range()` | shrink 후 비어 있는 L0/L1 page-table page 반환 |
| `kernel/vm.c:uvmunmap()` / `uvmdealloc()` | unmap 시 reference-counted free, private L0 보장, empty page-table pruning |
| `kernel/vm.c:uvmfree()` / `freewalk()` | process exit 시 shared L0 release |
| `kernel/vm.c:uvmclear()` | guard page PTE 수정 전 private L0 보장 |
| `kernel/vm.c:vmfault()` | lazy allocation이 `mappages()`를 통해 private L0 invariant를 유지 |
| `kernel/trap.c:usertrap()` | store page fault를 COW resolver로 dispatch |
| `kernel/trap.c:prepare_return()` | 현재 process의 trapframe slot VA를 `sscratch`에 설정 |
| `kernel/trampoline.S` | 고정 `TRAPFRAME` base 대신 `sscratch`의 trapframe slot VA로 register save/restore |
| `kernel/proc.c:proc_mapstacks()` | boot-time `NPROC` kernel stack preallocation 제거 |
| `kernel/proc.c:allocproc()` / `freeproc()` | active process에 대해서만 kernel stack map/free |
| `kernel/proc.c:scheduler()` | recycled KSTACK mapping 사용 전 local TLB flush |
| `kernel/proc.c:allocproc()` / `freeproc()` | trapframe page 직접 할당 대신 trapframe slot pool 사용, page table 해제 후 trapframe slot 반환 |
| `kernel/proc.c:proc_pagetable()` / `proc_freepagetable()` | trapframe slot이 속한 physical page를 `TRAPFRAME` VA에 mapping하고 top branch 공유/release |
| `kernel/riscv.h` | `sscratch` CSR write helper 추가 |
| `kernel/pipe.c:pipealloc()` / `pipeclose()` | pipe object를 page 단위 pool slot으로 할당/해제 |
| `kernel/pipe.c:pipealloc_slot()` / `pipefree_slot()` | pipe pool bitmap 관리와 빈 pool page 반환 |
| `kernel/main.c:main()` | boot 중 `pipeinit()`으로 pipe pool lock 초기화 |
| `kernel/defs.h` | `pipeinit()`, `kvmunmap()`, `uvmmap_traptop()`, `uvmunmap_traptop()` prototype 추가 |
| `kernel/virtio_disk.c:virtio_disk_init()` | desc/avail/used virtio queue memory를 하나의 page에 packing |
| `kernel/sysproc.c:sys_ptpages()` | Part 1 syscall 구현 |
| `kernel/proc.c:procdump()` | debugging용 `freemem`, `ptpages` 출력 |

### 2.17 Corner cases

구현 중 고려한 corner case는 다음과 같다.

| Corner case | 처리 전략 |
| --- | --- |
| lazy allocation hole이 있는 address space를 fork | missing/invalid PTE는 `uvmcopy()`에서 skip한다. |
| read-only text page에 write | `PTE_COW`가 없으므로 `cowfault()`가 실패하고 process가 kill된다. |
| COW page refcount가 1인 상태에서 write | allocate/copy 없이 PTE permission만 writable로 복구한다. |
| `copyout()`이 COW page에 write | `cowfault()`를 직접 호출해 user trap 없이 COW를 resolve한다. |
| shared L0 안의 PTE를 unmap | normal unmap은 먼저 private L0를 만든 뒤 PTE를 clear한다. |
| process exit 중 shared L0 처리 | leaf PTE는 지우지 않고 data page refcount만 감소시킨 뒤 `freewalk()`에서 L0 reference를 release한다. |
| trapframe/trampoline 근처 L0 sharing | `l0base + L0SPAN > TRAPFRAME`이면 L0 sharing을 포기하고 page-by-page fallback을 사용한다. |
| child size 밖의 valid PTE가 같은 L0에 존재 | partial sharing이 child에게 불필요한 mapping을 노출할 수 있으므로 fallback한다. |
| `fork()` 도중 allocation failure | child에 설치한 mapping을 rollback하고 reference count를 되돌린다. |
| trapframe slot이 page base가 아님 | `TRAPFRAME + ((uint64)p->trapframe & (PGSIZE - 1))`를 `sscratch`에 저장해 trampoline이 정확한 slot offset을 사용한다. |
| trapframe pool page의 마지막 slot free | `used[]` bitmap이 0이면 trapframe physical page를 freelist에 반환한다. |
| trapframe/trampoline top branch 공유 | `traptoptable`이 같은 trapframe physical page를 쓰는 process의 top L1/L0 branch를 reference count로 관리한다. |
| top L0 range에 user page를 map | `mappages()`가 `[TOPL0BASE, TRAPFRAME)` mapping 전에 `uvmprivate_traptop()`으로 shared top branch를 private화한다. |
| shared top branch의 마지막 reference | `uvmunmap_traptop()`이 L0/L1 page-table page를 반환하고 `ptpages` counter를 감소시킨다. |
| `sbrk()` shrink 후 비어 있는 page-table page | `uvmprune_range()`가 empty L0/L1 page table을 확인해 반환한다. |
| pipe allocation 중 file 또는 pipe slot allocation failure | 이미 확보한 slot과 file object를 rollback한다. |
| pipe pool page의 마지막 slot free | `used[]` bitmap이 0이면 pipe pool physical page를 freelist에 반환한다. |
| virtio packed queue가 page 하나를 초과 | layout 계산 후 `PGSIZE` 초과를 검사해 panic한다. |
| virtio ring alignment | `avail`은 2-byte, `used`는 4-byte boundary로 align한다. |
| lazy kernel stack allocation failure | `allocproc()`이 이미 확보한 state를 `freeproc()`으로 rollback하고 실패를 반환한다. |
| recycled KSTACK VA의 stale TLB | `kvmunmap()`과 scheduler의 `sfence_vma()`로 stale local translation을 flush한다. |
| kernel stack guard page 유지 | 기존 `KSTACK()` VA layout을 유지하고 stack page 하나만 map하므로 guard page는 계속 unmapped 상태로 남는다. |
| kernel `walk()`가 L1 leaf PTE를 만남 | `PTE_R/W/X`가 set된 상위 leaf는 page-table page가 아니므로 따라가지 않고 실패를 반환한다. |
| superpage 조건을 만족하지 않는 kernel mapping | alignment 또는 size 조건이 맞지 않는 앞/뒤 조각은 기존 4 KiB `mappages()` 경로로 매핑한다. |
| multi-hart concurrent COW/unmap/fork | `pref.lock`, `ptlock`, `cowlock`으로 shared metadata update를 보호하고 PTE 변경 후 `sfence_vma()`를 수행한다. |

## 3. Optimizations

### 3.1 Data page COW

Part 2의 핵심 최적화는 `fork()`에서 user data page를 복사하지 않는 것이다. `fork()` 직후에는 parent와 child가 같은 physical page를 read-only COW mapping으로 공유한다.
실제 copy는 write가 발생한 page에 대해서만 수행된다. 따라서 read-only workload나 child가 곧바로 `exec()`하는 workload에서 memory와 time overhead가 크게 줄어든다.

### 3.2 L0 page-table COW

Part 3에서는 child를 만들 때 L0 page-table page도 공유한다.
L0 page table 하나는 최대 512개 user page mapping을 담으므로, large heap process를 여러 번 fork하는 경우 child마다 L0 page-table page를 새로 allocate하지 않아도 된다.
`cowtest`의 Part 3 phase에서 L0 count가 Part 2보다 적게 유지되는 것으로 효과를 확인했다.

### 3.3 Refcount 1 fast path

COW fault 시 old physical page의 refcount가 1이면 더 이상 공유 중인 process가 없다.
이 경우 새 page를 allocate하고 copy할 필요 없이 현재 PTE에서 `PTE_COW`를 clear하고 `PTE_W`를 set한다.
이 최적화는 exit 이후 남은 process가 COW page에 write할 때 불필요한 page copy를 제거한다.

### 3.4 Bonus: compact lazy refcount metadata

최종 구현은 reference count metadata를 작게 유지하기 위해 두 가지를 동시에 적용한다.
첫째, allocator가 실제로 관리하는 physical range인 `KERNBASE..PHYSTOP`만 refcount 대상으로 삼는다.
둘째, reference count entry를 `uint8`로 저장한다. `cowtest`와 xv6의 process 수 범위에서는 한 physical page의 reference count가 255를 넘지 않으므로 1 byte counter로 충분하다.

또한 refcount table 전체를 boot 시점에 고정 array로 잡아두지 않는다.
현재 코드베이스는 다음 lazy paged table을 사용한다.

```c
#define NPHYSPAGES ((PHYSTOP - KERNBASE) / PGSIZE)
#define REFCNT_PER_PAGE PGSIZE
#define NREFPAGES ((NPHYSPAGES + REFCNT_PER_PAGE - 1) / REFCNT_PER_PAGE)

struct {
  struct spinlock lock;
  uint8 *pages[NREFPAGES];
  uint16 used[NREFPAGES];
} pref;
```

`pages[]` 자체는 pointer 8개와 `used[]` 8개만 가지므로 static memory 사용량은 매우 작다.
실제 refcount metadata page는 해당 16 MiB physical range에서 allocated page가 생길 때만 `kalloc_raw()`로 확보된다.
반대로 그 metadata page 안의 모든 refcount가 0이 되면 `used[]`가 0이 되고, metadata page도 `kfree_raw()`로 반환된다.

이 방식은 allocation accounting을 숨기지 않는다. metadata page는 freelist에서 실제로 빠지고 `freemem`이 감소한다.
다만 필요하지 않은 physical range에 대해서는 metadata page를 만들지 않는다.

### 3.5 Bonus: validation before L0 copy

Part 3의 `cowfault()`는 shared L0 안의 PTE를 수정하기 전에 `ensure_private_l0()`를 호출해야 한다.
하지만 모든 store page fault가 COW fault는 아니다. read-only text page write, invalid address write, lazy allocation으로 처리할 수 없는 bad write fault도 `cowfault()`에 먼저 들어온다.

최종 구현에서는 먼저 PTE가 valid, user, `PTE_COW`인지 확인하고, COW fault가 맞는 경우에만 L0를 private copy한다.
이후 PTE를 다시 walk하여 같은 조건을 재확인하고 PTE를 갱신한다.

같은 원칙을 `uvmunmap_range()`에도 적용했다.
normal unmap에서는 shared L0의 leaf PTE를 지우기 전에 private L0가 필요하지만, 해당 VA에 PTE가 없거나 invalid인 경우에는 실제로 지울 mapping이 없다.
따라서 최종 구현은 먼저 `walk()`와 `PTE_V` 검증을 수행하고, valid mapping이 있을 때만 `ensure_private_l0()`를 호출한다.
private L0 copy 이후에는 PTE pointer가 바뀔 수 있으므로 다시 `walk()`하여 PTE를 재검증한다.

이 개선은 정상 `cowtest`의 write phase 수치를 크게 바꾸지는 않는다. `cowtest`의 heap writes는 모두 진짜 COW fault이고, normal unmap 대상도 대부분 실제 mapping이기 때문이다.
그러나 bad fault나 sparse unmap이 섞인 hidden stress workload에서는 불필요한 L0 copy를 피할 수 있고, correctness 측면에서도 "수정할 필요가 있는 PTE인지 확인한 뒤 private copy한다"는 흐름이 더 명확하다.

### 3.6 Bonus: trapframe page packing

README의 Part 3 memory breakdown에는 child마다 trapframe page 하나가 필요하다고 설명되어 있다.
이 page는 `fork()` 직후 child 수만큼 증가하므로, in-action memory usage를 줄이는 좋은 대상이다.

최종 구현에서는 trapframe을 physical page 단위로 독점하지 않고 slot 단위로 packing한다.
한 trapframe은 288 bytes이고 4 KiB page 하나에는 14개 trapframe slot이 들어간다.
따라서 `cowtest`처럼 parent와 10개 child 정도가 동시에 존재하는 workload에서는 기존 11 trapframe pages가 1 trapframe pool page로 줄어든다.

다만 xv6 trampoline code는 원래 모든 process의 trapframe이 같은 VA인 `TRAPFRAME`에 있다고 가정한다.
slot packing을 적용하면 각 process의 trapframe은 같은 mapped page 안의 서로 다른 offset에 있으므로, trapframe VA도 `TRAPFRAME + offset`이 되어야 한다.
이를 위해 `prepare_return()`이 현재 process의 trapframe slot VA를 `sscratch`에 저장하고, `trampoline.S`가 trap 진입과 복귀에서 그 값을 사용하도록 바꾸었다.

### 3.7 Bonus: kernel direct map 2 MiB superpage

기존 kernel page table은 PLIC의 64 MiB MMIO range와 `KERNBASE..PHYSTOP` direct map을 모두 4 KiB leaf PTE로 매핑했다.
Sv39에서 2 MiB마다 L0 page-table page 하나가 필요하므로, 큰 aligned range를 4 KiB leaf로만 매핑하면 kernel page-table page가 수십 개 이상 소모된다.

최종 구현은 `kvmmap()`이 boot-time kernel mapping을 만들 때 가능한 구간을 2 MiB L1 leaf PTE로 설치한다.
PLIC과 `KERNBASE..PHYSTOP` 대부분은 VA와 PA가 모두 2 MiB aligned라 superpage로 매핑할 수 있고, `etext` 전후의 aligned되지 않은 작은 조각은 기존 4 KiB mapping으로 처리한다.

이 최적화는 user page table의 COW 설계와 분리되어 있다.
다만 kernel page table에도 L1 leaf가 생기므로, 일반 `walk()`는 상위 level에서 leaf PTE를 만나면 하위 page-table page로 착각하지 않도록 `PTE_R/W/X`를 검사한다.

### 3.8 Bonus: pipe object pooling

`cowtest`는 pipe를 여러 개 만들어 parent/child synchronization에 사용한다.
기존 구현에서는 pipe 하나가 4 KiB page 하나를 독점하므로, pipe object가 실제로 필요한 크기보다 큰 physical memory overhead를 만든다.

최종 구현은 pipe object를 page 단위 pool에 slot으로 배치한다.
현재 `struct pipe` 크기 기준 한 physical page에 여러 pipe object가 들어가므로, `cowtest`처럼 pipe 4개가 동시에 존재하는 경우 기존 4 pages 대신 pool page 하나로 처리할 수 있다.

### 3.9 Bonus: virtio queue ring packing

virtio disk queue는 boot 중 `virtio_disk_init()`에서 항상 초기화된다.
따라서 pipe pool과 달리 workload가 pipe를 만들기 전에도 baseline memory usage에 바로 영향을 준다.

기존 구현은 descriptor table, available ring, used ring에 각각 page 하나를 사용했다.
최종 구현은 세 structure를 한 page에 packing하므로 boot-time queue memory가 3 pages에서 1 page로 줄어든다.

### 3.10 Bonus: lazy kernel stack allocation

기존 xv6는 boot 중 `NPROC`개 kernel stack page를 모두 할당한다.
하지만 대부분의 시점에는 실제 active process 수가 `NPROC`보다 훨씬 작다.
최종 구현은 active process가 생기는 `allocproc()` 시점에만 kernel stack page를 할당하고, `freeproc()`에서 그 page를 반환한다.

이 방식은 initial `sh`처럼 active process가 `init`과 `sh` 정도인 상태에서 가장 큰 효과가 있다.
`NPROC=64` 중 2개 stack만 필요하므로 boot-time stack preallocation 대비 62 pages를 절약한다.
`cowtest` write phase에서는 `init`, `sh`, parent `cowtest`, 10개 child가 동시에 살아 있어 13개 stack이 필요하고, 따라서 64개 preallocation 대비 51 pages를 절약한다.

guard page를 잃지 않기 위해 direct-map stack으로 바꾸지 않고 기존 `KSTACK()` virtual layout을 유지했다.
대신 shared kernel page table의 stack mapping이 재사용되므로, unmap과 context switch 직전 `sfence_vma()`로 stale TLB 위험을 줄였다.

### 3.11 Bonus: shared trapframe/trampoline top branch

trapframe slot packing은 trapframe physical page 낭비를 줄이지만, 각 process의 user page table에는 여전히 `TRAPFRAME`과 `TRAMPOLINE`을 위한 top L1/L0 page-table page가 필요하다.
특히 같은 trapframe pool page에 여러 process의 slot이 들어가면, 이 supervisor-only mapping은 physical page base도 같고 PTE 내용도 동일하다.

최종 구현은 이 top page-table branch를 `traptoptable`로 공유한다.
initial `sh` 상태에서는 `init`과 `sh`가 같은 trapframe pool page를 사용하므로 top branch 하나를 공유할 수 있고, `cowtest`의 parent/child 구간에서도 trapframe pool page 단위로 L1/L0 branch가 재사용된다.

이 최적화 적용 후 PART3 `cowtest`에서 initial baseline은 `ptpages=[L2:2, L1:3, L0:3]`이 되었고, `cowtest` 중 최저 `freemem`은 27310으로 관찰되었다.
`PHASE 3/4`의 page-table count는 `[L2:13, L1:14, L0:124]`로 유지되었다.

### 3.12 Bonus: empty page-table pruning

`sbrk()` shrink나 sparse unmap은 leaf page를 반환한 뒤에도 empty L0/L1 page-table page를 남길 수 있다.
이 page-table page들은 process exit 전까지는 다시 사용되지 않을 수 있으므로, in-action memory usage를 줄이려면 shrink 직후 반환하는 편이 낫다.

최종 구현은 `uvmdealloc()`에서 leaf unmap 직후 `uvmprune_range()`를 호출해 완전히 비어 있는 L0와 L1 page-table page를 회수한다.
이때 shared L0 page table과 trapframe/trampoline special range는 건드리지 않아 Part 3 sharing invariant를 유지한다.

## 4. Testing and Validation

### 4.1 Build commands

Part별로 compile-time flag를 바꿔 직접 검증했다.

Part 2:

```sh
make clean
make CC='riscv64-linux-gnu-gcc -DPART2' fs.img
make CC='riscv64-linux-gnu-gcc -DPART2' qemu
```

Part 3:

```sh
make clean
make CC='riscv64-linux-gnu-gcc -DPART3' fs.img
make CC='riscv64-linux-gnu-gcc -DPART3' qemu
```

QEMU는 기본 multi-hart 설정에서 실행했다. test 중간과 종료 후에는 xv6 console에서 `Ctrl-p`를 사용해 `freemem`과 `ptpages`가 원래 baseline으로 돌아오는지 확인했다.

### 4.2 Part 1 validation

`ptpages()`는 `cowtest` 출력과 `Ctrl-p`의 `procdump()` 출력으로 검증했다. 최종 build의 boot 직후 baseline은 다음과 같이 관찰되었다.

```text
freemem=32701
ptpages=[L2:2, L1:3, L0:3]
```

`cowtest` 각 phase에서 `ptpages=[L2:... L1:... L0:...]` 값이 증가하고, test 종료 후 baseline으로 돌아오는 것을 확인했다. 이를 통해 allocation path와 free path에서 counter가 대칭적으로 동작함을 확인했다.

### 4.3 Part 2 validation

현재 코드 기준 Part 2 build에서 `cowtest`를 실행했다. 주요 결과는 다음과 같다.

```text
cowtest: heap size=20 MiB NL0=10 NCHILD=10
freemem=32688 ptpages=[L2:3 L1:6 L0:6]; PHASE 0
freemem=27557 ptpages=[L2:3 L1:6 L0:16]; PHASE 1
freemem=27387 ptpages=[L2:13 L1:26 L0:136]; PHASE 2
freemem=27287 ptpages=[L2:13 L1:26 L0:136]; PHASE 3
freemem=27287 ptpages=[L2:13 L1:26 L0:136]; PHASE 4
freemem=27557 ptpages=[L2:3 L1:6 L0:16]; PHASE 5
cowtest: OK
```

종료 후 `Ctrl-p` baseline은 다음과 같았다.

```text
freemem=32700
ptpages=[L2:2, L1:4, L0:4]
```

이 결과는 Part 2에서 data page COW가 정상 동작하고, child exit 이후 reference-counted free가 page leak 없이 원래 상태로 회복됨을 보여준다.
Part 2에서는 data page는 공유되지만 child마다 L0 page-table page가 필요하므로 `PHASE 2`에서 L0 count가 136까지 증가한다.

### 4.4 Part 3 validation

현재 코드 기준 Part 3 build에서 `cowtest`를 실행했다. 주요 결과는 다음과 같다.

```text
cowtest: heap size=20 MiB NL0=10 NCHILD=10
freemem=32691 ptpages=[L2:3 L1:4 L0:4]; PHASE 0
freemem=27560 ptpages=[L2:3 L1:4 L0:14]; PHASE 1
freemem=27510 ptpages=[L2:13 L1:14 L0:24]; PHASE 2
freemem=27310 ptpages=[L2:13 L1:14 L0:124]; PHASE 3
freemem=27310 ptpages=[L2:13 L1:14 L0:124]; PHASE 4
freemem=27560 ptpages=[L2:3 L1:4 L0:14]; PHASE 5
cowtest: OK
```

Part 2와 비교하면 `PHASE 2`에서 L0 page-table page 수가 136이 아니라 24로 유지되고, `freemem`도 27387에서 27510으로 123 pages 높게 유지된다. 이는 child들이 parent의 L0 page table을 공유하고, trapframe/trampoline top branch도 pool page 단위로 공유하고 있음을 보여준다.
이후 write가 발생하는 phase에서는 필요한 L0만 private copy되면서 L0 count가 증가한다.

`cowtest` 종료 후 `Ctrl-p` baseline은 다음과 같이 회복되었다.

```text
freemem=32701
ptpages=[L2:2, L1:3, L0:3]
```

이를 통해 shared L0 release path와 data page release path가 모두 leak 없이 동작함을 확인했다.

### 4.5 `usertests -q`

Part 3 build에서 `usertests -q`를 실행했고 전체 test가 통과했다.

```text
ALL TESTS PASSED
```

종료 후 `Ctrl-p` baseline도 다음과 같이 원래 값으로 돌아왔다.

```text
freemem=32701
ptpages=[L2:2, L1:3, L0:3]
```

`usertests -q`는 `fork`, `exec`, `sbrk`, lazy allocation, file system copyout, pipe, wait, exit 등 다양한 kernel path를 함께 검증한다.
특히 `copyout()`에서 COW를 직접 처리하지 않으면 pipe/read/write 계열 test에서 문제가 발생할 수 있으므로, 이 test 통과는 user trap 외 kernel-mediated write path까지 검증했다는 의미가 있다.

### 4.6 Bonus validation

Bonus 구현은 현재 코드베이스 기준으로 다음 열 가지를 포함한다.

- `uint8` 기반 lazy paged refcount metadata
- COW fault validation before L0 copy
- `uvmunmap_range()` validation before L0 copy
- trapframe page packing
- kernel direct map과 PLIC의 2 MiB superpage mapping
- pipe object pooling
- virtio queue ring packing
- lazy kernel stack allocation
- trapframe/trampoline top page-table branch sharing
- empty L0/L1 page-table pruning after dealloc

최종 Part 3 build는 다음 명령으로 새로 빌드한 뒤 QEMU에서 직접 검증했다.

```sh
make clean
make CC='riscv64-linux-gnu-gcc -DPART3' fs.img
make CC='riscv64-linux-gnu-gcc -DPART3' qemu
```

최종 관찰 결과는 다음과 같다.

| Metric | Value |
| --- | --- |
| initial `sh` freemem | 32701 |
| initial `sh` ptpages | `[L2:2, L1:3, L0:3]` |
| `cowtest` minimum freemem | 27310 |
| `cowtest` result | `cowtest: OK` |
| `usertests -q` result | `ALL TESTS PASSED` |
| after tests freemem | 32701 |
| after tests ptpages | `[L2:2, L1:3, L0:3]` |

`cowtest`에서 관찰한 최저 `freemem`은 `PHASE 3`과 `PHASE 4`의 27310이었다.
최종 상태에서 `cowtest` 종료 후와 `usertests -q` 종료 후 모두 다음 baseline으로 회복되었다.

```text
freemem=32701
ptpages=[L2:2, L1:3, L0:3]
```

따라서 Bonus 구현은 `freemem` accounting을 숨기지 않으면서 benchmark 중 memory usage를 줄이고, leak-free property도 유지했다.

### 4.7 가장 시간이 오래 걸린 부분

가장 시간이 오래 걸린 부분은 Part 3의 shared L0 teardown과 PTE modification path 정리였다.
Part 2의 data page COW는 leaf PTE와 physical page refcount만 맞추면 되지만, Part 3에서는 L0 page-table page 자체가 공유되기 때문에 kernel 내부의 모든 PTE 수정 경로가 shared L0를 건드릴 가능성을 고려해야 했다.

특히 다음 세 가지가 어려웠다.

- normal unmap과 process teardown을 같은 방식으로 처리하면 shared L0의 PTE를 다른 process까지 지워버릴 수 있다.
- process teardown에서 shared L0를 매번 private copy하면 correctness는 맞출 수 있어도 메모리 절감 목적과 맞지 않는다.
- `copyout()`, `mappages()`, `uvmclear()`, lazy allocation처럼 user trap이 아닌 kernel path에서도 COW와 L0 privatization이 필요하다.

최종 구현에서는 `uvmunmap_range(..., teardown)`으로 normal unmap과 teardown을 분리하고, leaf PTE를 수정하는 경로가 `ensure_private_l0()`를 거치도록 정리했다.

## 5. 최종 검증 요약

- Part 1: `ptpages()` 값이 `cowtest` phase별 증가/감소와 `Ctrl-p` baseline 회복으로 검증되었다.
- Part 2: 현재 코드 기준 `-DPART2` build에서 `cowtest: OK`를 확인했고, minimum `freemem=27287`, 종료 후 baseline `freemem=32700`, `ptpages=[L2:2, L1:4, L0:4]`로 복구되었다.
- Part 3: 현재 코드 기준 `-DPART3` build에서 `cowtest: OK`를 확인했고, Part 2 대비 `PHASE 2` L0 count가 136에서 24로 감소했다.
- Regression: `-DPART3` build에서 `usertests -q`가 `ALL TESTS PASSED`를 출력했다.
- Bonus: lazy paged refcount metadata, validation-before-copy, trapframe packing, kernel direct-map superpage mapping, pipe object pooling, virtio queue ring packing, lazy kernel stack allocation, trapframe/trampoline top branch sharing, empty page-table pruning을 포함한 최종 Part 3 build에서 initial `sh` `freemem=32701`, `cowtest` minimum `freemem=27310`을 확인했다.

## 6. AI Disclaimer

Bonus 구현 과정에서는 AI의 도움을 일부 받았다.
특히 `freemem`을 개선할 수 있는 지점을 찾을 때, boot 직후 baseline `freemem`을 늘리는 방향과 `cowtest` 실행 중 in-action memory usage를 줄이는 방향으로 나누어 optimization 후보를 발상하는 데 도움을 받았다.

예를 들어 kernel direct-map superpage, virtio queue ring packing, lazy kernel stack allocation, trapframe/trampoline top branch sharing은 주로 boot-time 또는 process creation path의 allocation을 줄이는 후보로 검토했고, trapframe packing, pipe object pooling, empty page-table pruning은 workload 중 동시에 살아 있거나 더 이상 필요 없는 small kernel object/page-table page의 낭비를 줄이는 후보로 검토했다.
최종 구현, 코드 통합, 테스트 실행, 결과 해석은 xv6 코드와 실제 `make`/QEMU 검증 결과를 기준으로 확인했다.
