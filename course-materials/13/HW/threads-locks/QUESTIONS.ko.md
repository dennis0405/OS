# 13강 HW - Locks (`x86.py`)

출처: OSTEP Chapter 28, *Locks* 하단 Homework (Simulation)

이 과제의 목적은 `x86.py` simulator로 여러 lock 구현을 instruction interleaving 관점에서 살펴보는 것이다. 핵심은 "critical section을 한 번에 한 thread만 실행하게 만드는가", 그리고 "맞게 동작하더라도 CPU를 얼마나 낭비하는가"를 구분해서 보는 것이다.

## 파일

- `x86.py`: OSTEP thread interleaving simulator. 1200줄 정도라 Notion 본문에는 넣지 않는다.
- `flag.s`: 단일 memory flag로 lock을 흉내 내는 잘못된 구현
- `test-and-set.s`: `xchg` atomic instruction으로 만든 spin lock
- `peterson.s`: Peterson's algorithm 구현
- `ticket.s`: ticket lock 구현
- `yield.s`: lock 획득 실패 시 spin 대신 `yield`하는 구현
- `test-and-test-and-set.s`: 먼저 일반 load로 lock 상태를 보고, free로 보일 때만 `xchg`하는 구현
- 그 밖의 원본 파일: `README.md`, `loop.s`, `simple-race.s`, `flag-withcallret.s`, `looping-race-withlock-withcallret.s`, `test-mov.s`

## 실행 예시

```bash
cd 13/HW/threads-locks
python3 x86.py -p flag.s -t 2 -M flag,count -R ax,bx -c
python3 x86.py -p test-and-set.s -t 2 -a bx=10,bx=10 -i 5 -M mutex,count -S -c
python3 x86.py -p peterson.s -t 2 -a bx=0,bx=1 -i 3 -M flag,turn,count -c
python3 x86.py -p ticket.s -t 2 -a bx=1000,bx=1000 -i 50 -M ticket,turn,count -S -c
```

자주 쓰는 flag:

- `-p`: 실행할 `.s` 파일
- `-t`: thread 수
- `-a`: thread별 register 초기값
- `-i`: interrupt interval
- `-P`: 수동 schedule 지정. 예를 들어 `000111`은 thread 0을 3 instruction, thread 1을 3 instruction 실행하는 패턴이다.
- `-M`: 추적할 memory 변수
- `-R`: 추적할 register
- `-S`: instruction 수 통계 출력
- `-c`: 실제 값을 계산해서 출력

## Source Code

### `flag.s`

```asm
.var flag
.var count

.main
.top

.acquire
mov  flag, %ax      # get flag
test $0, %ax        # if we get 0 back: lock is free!
jne  .acquire       # if not, try again
mov  $1, flag       # store 1 into flag

# critical section
mov  count, %ax     # get the value at the address
add  $1, %ax        # increment it
mov  %ax, count     # store it back

# release lock
mov  $0, flag       # clear the flag now

# see if we're still looping
sub  $1, %bx
test $0, %bx
jgt .top

halt
```

### `test-and-set.s`

```asm
.var mutex
.var count

.main
.top

.acquire
mov  $1, %ax
xchg %ax, mutex     # atomic swap of 1 and mutex
test $0, %ax        # if we get 0 back: lock is free!
jne  .acquire       # if not, try again

# critical section
mov  count, %ax     # get the value at the address
add  $1, %ax        # increment it
mov  %ax, count     # store it back

# release lock
mov  $0, mutex

# see if we're still looping
sub  $1, %bx
test $0, %bx
jgt .top

halt
```

### `peterson.s`

```asm
# array of 2 integers (each size 4 bytes)
# load address of flag into fx register
# access flag[] with 0(%fx,%index,4)
# where %index is a register holding 0 or 1
# index reg contains 0 -> flag[0], if 1->flag[1]
.var flag   2

# global turn variable
.var turn

# global count
.var count

.main

# put address of flag into fx
lea flag, %fx

# assume thread ID is in bx (0 or 1, scale by 4 to get proper flag address)
mov %bx, %cx   # bx: self, now copies to cx
neg %cx        # cx: - self
add $1, %cx    # cx: 1 - self

.acquire
mov $1, 0(%fx,%bx,4)    # flag[self] = 1
mov %cx, turn           # turn       = 1 - self

.spin1
mov 0(%fx,%cx,4), %ax   # flag[1-self]
test $1, %ax
jne .fini               # if flag[1-self] != 1, skip past loop to .fini

.spin2                  # just labeled for fun, not needed
mov turn, %ax
test %cx, %ax           # compare 'turn' and '1 - self'
je .spin1               # if turn==1-self, go back and start spin again

# fall out of spin
.fini

# do critical section now
mov count, %ax
add $1, %ax
mov %ax, count

.release
mov $0, 0(%fx,%bx,4)    # flag[self] = 0

# end case: make sure it's other's turn
mov %cx, turn           # turn       = 1 - self
halt
```

### `ticket.s`

```asm
.var ticket
.var turn
.var count

.main
.top

.acquire
mov $1, %ax
fetchadd %ax, ticket  # grab a ticket
.tryagain
mov turn, %cx         # check if it's your turn
test %cx, %ax
jne .tryagain

# critical section
mov  count, %ax       # get the value at the address
add  $1, %ax          # increment it
mov  %ax, count       # store it back

# release lock
mov $1, %ax
fetchadd %ax, turn

# see if we're still looping
sub  $1, %bx
test $0, %bx
jgt .top

halt
```

### `yield.s`

```asm
.var mutex
.var count

.main
.top

.acquire
mov  $1, %ax
xchg %ax, mutex     # atomic swap of 1 and mutex
test $0, %ax        # if we get 0 back: lock is free!
je .acquire_done
yield               # if not, yield and try again
j .acquire
.acquire_done

# critical section
mov  count, %ax     # get the value at the address
add  $1, %ax        # increment it
mov  %ax, count     # store it back

# release lock
mov  $0, mutex

# see if we're still looping
sub  $1, %bx
test $0, %bx
jgt .top

halt
```

### `test-and-test-and-set.s`

```asm
.var mutex
.var count

.main
.top

.acquire
mov  mutex, %ax
test $0, %ax
jne .acquire
mov  $1, %ax
xchg %ax, mutex     # atomic swap of 1 and mutex
test $0, %ax        # if we get 0 back: lock is free!
jne .acquire        # if not, try again

# critical section
mov  count, %ax     # get the value at the address
add  $1, %ax        # increment it
mov  %ax, count     # store it back

# release lock
mov  $0, mutex

# see if we're still looping
sub  $1, %bx
test $0, %bx
jgt .top

halt
```

## 문제

### 1번

`flag.s`를 살펴보라. 이 코드는 단일 memory flag로 locking을 "구현"한다. assembly를 이해할 수 있는가?

<details>
<summary>`정답`</summary>

	`flag.s`는 `flag`가 0이면 lock이 비어 있다고 보고, 1이면 누군가 사용 중이라고 본다.

	획득 과정은 다음과 같다.

	1. `mov flag, %ax`: 현재 flag 값을 읽는다.
	2. `test $0, %ax`: 읽은 값이 0인지 검사한다.
	3. `jne .acquire`: 0이 아니면 다시 시도한다.
	4. `mov $1, flag`: 0이었다면 flag를 1로 바꾼다.

	critical section은 `count`를 읽고 1 증가시킨 뒤 다시 저장한다. release는 `mov $0, flag`로 flag를 0으로 되돌린다.

	문제는 "flag가 0인지 확인하는 동작"과 "flag를 1로 바꾸는 동작"이 atomic하지 않다는 점이다. 두 thread가 둘 다 flag 0을 읽은 뒤 각각 1을 저장하면, 둘 다 lock을 얻었다고 착각하고 critical section에 들어갈 수 있다.

</details>

### 2번

default 설정으로 `flag.s`를 실행하면 제대로 동작하는가? `-M`, `-R`, `-c`를 사용해 변수와 register를 추적하라. 최종 `flag` 값이 무엇일지 예측할 수 있는가?

<details>
<summary>`정답`</summary>

	default 실행 예시는 다음과 같다.

	```bash
	python3 x86.py -p flag.s -t 2 -M flag,count -R ax,bx -c
	```

	default interrupt interval은 50이고, `%bx`는 기본 0이다. 이 코드에서는 `%bx=0`이어도 critical section을 한 번 실행한 뒤 `%bx=-1`이 되어 종료한다. 실행해 보면 thread 0이 한 번, thread 1이 한 번 순서대로 실행되어 `count=2`, `flag=0`으로 끝난다.

	겉으로는 제대로 동작한다. 하지만 이는 lock이 올바르기 때문이 아니라 interrupt가 위험한 지점에서 발생하지 않았기 때문이다. 최종 `flag`는 release 때문에 0이 된다.

</details>

### 3번

`-a` flag로 `%bx` 값을 바꾸라. 예를 들어 thread 2개라면 `-a bx=2,bx=2`로 실행한다. 코드가 어떻게 동작하는가? 위 답이 어떻게 바뀌는가?

<details>
<summary>`정답`</summary>

	`%bx`는 loop counter 역할을 한다. `bx=2,bx=2`이면 각 thread가 critical section을 두 번 실행해야 하므로 기대 `count`는 4다.

	```bash
	python3 x86.py -p flag.s -t 2 -a bx=2,bx=2 -M flag,count -R ax,bx -c
	```

	default interrupt interval 50에서는 thread 0이 두 번 실행하고 종료한 뒤 thread 1이 두 번 실행하므로 `count=4`, `flag=0`으로 끝난다.

	하지만 `%bx`를 크게 만들면 한 thread가 끝나기 전에 interrupt가 발생할 가능성이 커진다. 그러면 `flag`의 read/test와 store 사이, 또는 `count`의 read/add/store 사이에 다른 thread가 끼어들 수 있고, `flag.s`가 실제 lock이 아니라는 문제가 드러난다.

</details>

### 4번

각 thread의 `%bx`를 큰 값으로 설정하고, `-i`로 interrupt frequency를 바꿔 보라. 어떤 값들이 나쁜 결과를 만들고, 어떤 값들이 좋은 결과를 만드는가?

<details>
<summary>`정답`</summary>

	예를 들어 `bx=10,bx=10`이면 기대 `count`는 20이다.

	```bash
	python3 x86.py -p flag.s -t 2 -a bx=10,bx=10 -i 5 -M flag,count -S -c
	```

	관찰 예시는 다음과 같다.

	- 나쁜 결과: `-i 1 -> count=10`, `-i 3 -> count=13`, `-i 5 -> count=18`, `-i 10 -> count=19`
	- 좋은 결과: `-i 11 -> count=20`, `-i 15 -> count=20`, `-i 21 -> count=20`

	더 넓게 보면 `bx=10,bx=10`, `-i 1..50`에서 많은 interval이 20보다 작은 값을 만든다. 나쁜 결과는 두 thread가 모두 lock이 free라고 판단하거나, critical section의 `count` read/add/write가 서로 겹칠 때 발생한다. 좋은 결과는 interrupt가 우연히 acquire-critical-release를 깨지 않는 위치에 놓일 때 나온다.

	따라서 이 lock은 "특정 schedule에서는 맞아 보일 수 있지만 일반적으로는 틀린" 구현이다.

</details>

### 5번

이제 `test-and-set.s`를 살펴보라. 이 코드는 `xchg` instruction을 사용해 단순 lock primitive를 만든다. lock acquire와 release는 어떻게 작성되어 있는가?

<details>
<summary>`정답`</summary>

	acquire는 다음 네 instruction이다.

	```asm
	mov  $1, %ax
	xchg %ax, mutex
	test $0, %ax
	jne  .acquire
	```

	`xchg %ax, mutex`는 atomic exchange다. 실행 전 `%ax=1`이므로 `mutex`에는 1이 저장되고, 기존 `mutex` 값이 `%ax`로 돌아온다.

	- 기존 `mutex=0`: `%ax=0`이 되어 lock 획득 성공
	- 기존 `mutex=1`: `%ax=1`이 되어 다른 thread가 lock을 들고 있음을 알게 되고 다시 시도

	release는 단순히 `mov $0, mutex`이다. atomic acquire는 `xchg`가 보장하고, release는 lock holder만 수행하므로 0으로 되돌리면 된다.

</details>

### 6번

`test-and-set.s`를 실행하면서 `-i`를 바꾸고, loop 횟수도 충분히 크게 만들어 보라. 코드는 항상 기대대로 동작하는가? CPU를 비효율적으로 사용하는 경우가 있는가? 어떻게 수치화할 수 있는가?

<details>
<summary>`정답`</summary>

	`test-and-set.s`는 correctness 면에서는 기대대로 동작한다. 예를 들어 `bx=100,bx=100`이면 기대 `count`는 200이고, 여러 interrupt interval에서 최종 `count=200`이 나온다.

	하지만 spin lock이라 lock이 이미 잡혀 있으면 대기 thread가 `xchg/test/jne`를 반복 실행한다. 이 instruction들은 실제 작업을 진전시키지 못하므로 CPU 낭비다.

	`-S`로 instruction 수를 보면 낭비를 수치화할 수 있다.

	```bash
	python3 x86.py -p test-and-set.s -t 2 -a bx=100,bx=100 -i 50 -M mutex,count -S -c
	```

	대표 관찰:

	- contention이 거의 없는 순차 실행 기준: 약 2202 instructions
	- `-i 10`: `count=200`, 약 2986 instructions
	- `-i 50`: `count=200`, 약 3354 instructions
	- `-i 100`: `count=200`, 약 3594 instructions

	즉 결과는 맞지만, interrupt timing에 따라 spin-wait instruction이 크게 늘어난다.

</details>

### 7번

`-P` flag로 locking code를 특정 schedule에서 테스트하라. 예를 들어 첫 번째 thread가 lock을 잡은 뒤 두 번째 thread가 acquire를 시도하는 schedule을 실행한다. 올바른 일이 발생하는가? 또 무엇을 테스트해야 하는가?

<details>
<summary>`정답`</summary>

	예시:

	```bash
	python3 x86.py -p test-and-set.s -t 2 -a bx=1,bx=1 -P 000111 -M mutex,count -S -c
	```

	이 schedule에서는 thread 0이 먼저 lock 획득 쪽을 진행하고, thread 1이 뒤이어 acquire를 시도한다. 관찰 결과 `count=2`, `mutex=0`으로 끝나므로 두 thread가 각각 한 번씩 critical section을 실행하고 lock은 release된다.

	추가로 확인할 만한 case:

	- lock이 free일 때 acquire가 즉시 성공하는가
	- lock이 held 상태일 때 다른 thread가 critical section에 들어가지 못하고 spin하는가
	- holder가 release한 뒤 waiter가 들어가는가
	- loop count를 늘려도 최종 `count`가 기대값과 같은가
	- thread 수를 늘렸을 때 correctness는 유지되지만 fairness는 보장되지 않을 수 있음을 볼 수 있는가

</details>

### 8번

`peterson.s`를 살펴보라. 이 코드는 Peterson's algorithm을 구현한다. 코드를 읽고 이해해 보라.

<details>
<summary>`정답`</summary>

	Peterson's algorithm은 두 thread를 위한 software-only mutual exclusion 알고리즘이다. 이 구현은 `%bx`에 thread id가 들어 있다고 가정한다.

	- `%bx`: self, 즉 현재 thread id. 0 또는 1이어야 한다.
	- `%cx`: `1 - self`, 즉 상대 thread id.
	- `flag[self] = 1`: 내가 들어가고 싶다고 표시한다.
	- `turn = 1 - self`: 상대에게 우선권을 준다.
	- while 조건: 상대도 들어가고 싶고(`flag[other] == 1`), turn이 상대라면 기다린다.

	따라서 둘이 동시에 들어가려 해도 `turn` 값 때문에 한 명만 통과한다. critical section 후에는 `flag[self]=0`으로 내려서 상대가 들어갈 수 있게 한다.

</details>

### 9번

`peterson.s`를 여러 `-i` 값으로 실행하라. 어떤 다른 behavior를 볼 수 있는가? 이 코드는 thread id를 가정하므로 `-a bx=0,bx=1`처럼 적절히 설정해야 한다.

<details>
<summary>`정답`</summary>

	올바른 실행 예시는 다음과 같다.

	```bash
	python3 x86.py -p peterson.s -t 2 -a bx=0,bx=1 -i 3 -M flag,turn,count -S -c
	```

	`-i 1..12`를 바꿔 보면 최종 `count`는 계속 2로 유지된다. 즉 두 thread가 각각 한 번씩만 critical section에 들어간다. 다만 instruction 수는 interleaving에 따라 달라진다.

	대표 관찰:

	- `-i 1`: `count=2`, 약 45 instructions
	- `-i 4`: `count=2`, 약 36 instructions
	- `-i 5`: `count=2`, 약 54 instructions

	차이는 한 thread가 `flag[other]`와 `turn`을 보며 spin하는 시간이 달라지기 때문이다. `%bx`를 제대로 지정하지 않으면 두 thread가 서로 다른 id라고 가정하는 Peterson 알고리즘의 전제가 깨진다.

</details>

### 10번

`-P` flag로 scheduling을 제어하여 `peterson.s`가 동작함을 "증명"할 수 있는가? mutual exclusion과 deadlock avoidance 관점에서 어떤 case를 보여야 하는가?

<details>
<summary>`정답`</summary>

	실제 증명은 모든 가능한 interleaving에 대한 논리적 argument가 필요하지만, simulator에서는 중요한 schedule을 직접 만들어 확인할 수 있다.

	예시:

	```bash
	python3 x86.py -p peterson.s -t 2 -a bx=0,bx=1 -P 000111 -M flag,turn,count -S -c
	python3 x86.py -p peterson.s -t 2 -a bx=0,bx=1 -P 010101 -M flag,turn,count -S -c
	python3 x86.py -p peterson.s -t 2 -a bx=0,bx=1 -P 00110011 -M flag,turn,count -S -c
	```

	확인해야 할 case:

	- 한 thread만 들어가려 할 때 즉시 critical section에 들어가는가
	- 두 thread가 동시에 들어가려 할 때 둘 다 `flag=1`이어도 `turn` 때문에 한 명만 들어가는가
	- 기다리던 thread가 상대의 release 후 들어가는가
	- 둘 다 영원히 기다리는 deadlock이 발생하지 않는가

	대표 schedule들에서 최종 `count=2`가 유지되고, critical section의 `count` update가 겹치지 않는다.

</details>

### 11번

`ticket.s`의 ticket lock 코드를 살펴보라. 책의 code와 맞는가? 그 다음 `-a bx=1000,bx=1000`으로 실행하라. thread들이 lock을 기다리며 많은 시간을 spin-waiting하는가?

<details>
<summary>`정답`</summary>

	`ticket.s`는 ticket lock 구조와 맞다.

	- `ticket`: 다음으로 배부할 ticket 번호
	- `turn`: 현재 입장 가능한 ticket 번호
	- acquire: `fetchadd %ax, ticket`으로 내 ticket을 받고, `turn == my_ticket`이 될 때까지 기다린다.
	- release: `fetchadd %ax, turn`으로 다음 ticket 차례로 넘긴다.

	실행 예시:

	```bash
	python3 x86.py -p ticket.s -t 2 -a bx=1000,bx=1000 -i 50 -M ticket,turn,count -S -c
	```

	관찰 결과 `ticket=2000`, `turn=2000`, `count=2000`으로 끝난다. correctness와 FIFO fairness는 유지된다.

	하지만 spin-waiting 비용은 크다.

	- `-i 10`: 약 33328 instructions
	- `-i 50`: 약 99463 instructions
	- `-i 100`: 약 198718 instructions

	interrupt interval이 커질수록 lock holder나 waiter가 긴 구간 실행되며 다른 thread가 자기 turn을 기다리는 시간이 커져 instruction 수가 늘어날 수 있다.

</details>

### 12번

thread를 더 추가하면 `ticket.s`는 어떻게 동작하는가?

<details>
<summary>`정답`</summary>

	thread 수를 늘려도 ticket lock은 FIFO 순서를 유지하므로 `count`는 기대값과 맞는다. 예를 들어 각 thread가 `bx=100`으로 100번씩 critical section에 들어가면 최종 `count`는 `100 * thread 수`가 된다.

	`-i 50`, `bx=100` 기준 관찰:

	- 2 threads: `count=200`, 약 9463 instructions
	- 3 threads: `count=300`, 약 14424 instructions
	- 4 threads: `count=400`, 약 19286 instructions
	- 5 threads: `count=500`, 약 24148 instructions

	즉 correctness와 fairness는 좋지만, thread가 많아질수록 기다리는 thread들이 `turn`을 반복해서 확인하므로 spin 비용이 증가한다.

</details>

### 13번

`yield.s`를 살펴보라. 여기서는 `yield` instruction으로 한 thread가 CPU를 양보할 수 있다. `test-and-set.s`는 spin으로 cycle을 낭비하지만 `yield.s`는 낭비하지 않는 scenario를 찾아라. 몇 instruction이 절약되는가? 어떤 경우에 이런 절약이 생기는가?

<details>
<summary>`정답`</summary>

	`yield.s`는 lock 획득에 실패하면 바로 `yield`해서 다른 thread에게 CPU를 넘긴다. single CPU 상황에서는 lock holder가 다시 실행되어 release해야 waiter가 진전할 수 있으므로, 계속 spin하는 것보다 yield가 유리할 수 있다.

	간단한 수동 schedule 예시:

	```bash
	python3 x86.py -p test-and-set.s -t 2 -a bx=1,bx=1 -P 000000111111 -M mutex,count -S -c
	python3 x86.py -p yield.s        -t 2 -a bx=1,bx=1 -P 000000111111 -M mutex,count -S -c
	```

	관찰 예:

	- `test-and-set.s`: 약 32 instructions
	- `yield.s`: 약 30 instructions

	더 큰 반복에서는 차이가 커질 수 있다.

	```bash
	python3 x86.py -p test-and-set.s -t 2 -a bx=100,bx=100 -i 50 -M mutex,count -S -c
	python3 x86.py -p yield.s        -t 2 -a bx=100,bx=100 -i 50 -M mutex,count -S -c
	```

	관찰 예:

	- `test-and-set.s`: `count=200`, 약 3354 instructions
	- `yield.s`: `count=200`, 약 2334 instructions

	절약은 lock holder가 아직 release하지 않았는데 waiter가 CPU를 받아 계속 spin할 때 생긴다. `yield`는 waiter가 CPU를 태우며 도는 대신 다른 thread가 실행될 기회를 준다. 단, schedule에 따라 `yield` 자체가 overhead가 되어 항상 더 적은 instruction을 보장하지는 않는다.

</details>

### 14번

마지막으로 `test-and-test-and-set.s`를 살펴보라. 이 lock은 무엇을 하는가? `test-and-set.s`와 비교해 어떤 절약을 도입하는가?

<details>
<summary>`정답`</summary>

	`test-and-test-and-set.s`는 먼저 일반 load로 `mutex`를 읽는다.

	```asm
	mov  mutex, %ax
	test $0, %ax
	jne .acquire
	```

	`mutex != 0`이면 lock이 사용 중이므로 비싼 atomic `xchg`를 하지 않고 일반 load/test loop만 돈다. `mutex == 0`처럼 보일 때만 `xchg`를 실행한다.

	정확성은 마지막 `xchg`가 보장한다. 여러 thread가 동시에 `mutex == 0`을 보더라도, 실제 lock 획득은 atomic exchange에서 한 thread만 성공한다.

	절약의 핵심은 instruction 수 자체라기보다 atomic operation 수와 cache invalidation traffic 감소다. 예를 들어 `bx=100,bx=100`, `-i 50` 기준:

	- `test-and-set.s`: `xchg` 약 488회
	- `test-and-test-and-set.s`: `xchg` 약 227회

	simulator에서는 일반 load/test도 같은 instruction으로 세기 때문에 전체 instruction 수가 더 많게 나올 수도 있다. 하지만 실제 hardware에서는 lock이 held인 동안 매번 atomic exchange를 하지 않는다는 점이 큰 이점이다.

</details>

## 핵심 요약

- `flag.s`는 check와 set이 atomic하지 않아 lock이 아니다.
- `test-and-set.s`는 correctness는 보장하지만 spin으로 CPU를 낭비할 수 있다.
- `Peterson's algorithm`은 2-thread에 한해 software-only mutual exclusion을 제공하지만 thread id 전제가 필요하다.
- `ticket lock`은 FIFO fairness를 제공하지만 waiter가 많거나 holder가 늦게 release하면 spin 비용이 커진다.
- `yield`는 single CPU에서 lock holder에게 실행 기회를 주어 spin 낭비를 줄일 수 있지만 schedule에 따라 overhead가 될 수도 있다.
- `test-and-test-and-set`은 lock이 held일 때 비싼 atomic `xchg`를 반복하지 않는 최적화다.

