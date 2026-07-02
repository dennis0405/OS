# 12강 HW - Threads Intro (`x86.py`)

출처: OSTEP Chapter 26, *Concurrency: An Introduction* 하단 Homework (Simulation)

이 과제의 목적은 `x86.py` simulator로 여러 thread의 instruction interleaving을 관찰하며 race condition과 critical section을 이해하는 것이다. 직접 코드를 실행하지 않고 풀 때는 아래 파일의 assembly를 눈으로 읽고, 각 명령이 register와 memory 값을 어떻게 바꾸는지 추적하면 된다.

## 파일

- `x86.py`: OSTEP thread interleaving simulator
- `loop.s`: register만 사용하는 단순 loop
- `looping-race-nolock.s`: shared memory를 lock 없이 갱신하는 race 예제
- `simple-race.s`: 단순 race 예제
- `wait-for-me.s`: 한 thread가 다른 thread를 기다리는 예제
- `README.md`: 원본 OSTEP homework 설명

## Source Code

`x86.py`는 약 1000줄이라 Notion에는 넣지 않는다. 눈으로 풀 때 직접 읽어야 하는 assembly file만 아래에 둔다.

### `loop.s`

```asm
.main
.top
sub  $1,%dx
test $0,%dx
jgte .top
halt
```

### `looping-race-nolock.s`

```asm
# assumes %bx has loop count in it

.main
.top
# critical section
mov 2000, %ax  # get 'value' at address 2000
add $1, %ax    # increment it
mov %ax, 2000  # store it back

# see if we're still looping
sub  $1, %bx
test $0, %bx
jgt .top

halt
```

### `simple-race.s`

```asm
.main
# this is a critical section
mov 2000(%bx), %ax   # get the value at the address
add $1, %ax          # increment it
mov %ax, 2000(%bx)   # store it back
halt
```

### `wait-for-me.s`

```asm
.main
test $1, %ax     # ax should be 1 (signaller) or 0 (waiter)
je .signaller

.waiter
mov  2000, %cx
test $1, %cx
jne .waiter
halt

.signaller
mov  $1, 2000
halt
```

## 문제

### 1번

먼저 `loop.s` 프로그램을 읽고 이해하라. 그 다음 아래 인자로 실행한다고 가정하라.

```bash
./x86.py -t 1 -p loop.s -i 100 -R dx
```

이 설정은 thread 1개, interrupt interval 100 instructions, register `%dx` 추적을 의미한다.

- 실행 중 `%dx` 값은 어떻게 변하는가?
- `-c` flag를 사용하면 답을 확인할 수 있다. `-c` 출력에서는 왼쪽에 각 instruction 실행 후의 register 또는 memory 값이 나온다.

<details>
<summary>`정답`</summary>

	- PDF 명령 그대로라면 `%dx` 초기값을 지정하지 않았으므로 기본값 0에서 시작한다.
	- `sub $1,%dx` 실행 후 `%dx = -1`.
	- `test $0,%dx` 후 `%dx` 값 자체는 그대로 -1.
	- `jgte .top`는 `-1 >= 0`이 아니므로 jump하지 않고 `halt`.
	- 따라서 `%dx` 변화는 `0 -> -1`이다.
	- 참고: README 예시처럼 `-a dx=3`을 붙이면 `%dx`는 `3 -> 2 -> 1 -> 0 -> -1`까지 내려간 뒤 종료한다.

</details>

### 2번

같은 `loop.s` 코드에 대해 다른 flag를 사용한다고 가정하라.

```bash
./x86.py -p loop.s -t 2 -i 100 -a dx=3,dx=3 -R dx
```

이 설정은 thread 2개를 만들고, 각 thread의 `%dx`를 3으로 초기화하며, `%dx`를 추적한다.

- 각 thread의 `%dx`는 어떤 값들을 거치는가?
- thread가 여러 개 존재한다는 사실이 계산 결과에 영향을 주는가?
- 이 코드에는 race가 있는가?

<details>
<summary>`정답`</summary>

	- 각 thread의 `%dx`는 독립 register이므로 둘 다 `3 -> 2 -> 1 -> 0 -> -1` 순서로 변한다.
	- interrupt interval이 100이라 thread 0이 먼저 끝나고, 이후 thread 1이 실행된다.
	- thread가 2개여도 shared memory를 건드리지 않고 각자 자기 register만 사용하므로 계산 결과에는 영향이 없다.
	- 이 코드에는 shared state에 대한 race가 없다.

</details>

### 3번

다음 실행을 가정하라.

```bash
./x86.py -p loop.s -t 2 -i 3 -r -R dx -a dx=3,dx=3
```

`-i 3`은 interrupt interval을 작게 만들고, `-r`은 interrupt interval을 random하게 만든다. 서로 다른 seed(`-s`)를 사용하면 다른 interleaving을 볼 수 있다.

- interrupt가 더 자주 발생하면 결과가 바뀌는가?
- interleaving은 바뀌지만, 각 thread가 자기 register만 다루는 경우 결과가 달라지는지 생각해 보라.

<details>
<summary>`정답`</summary>

	- interrupt가 자주 발생하면 두 thread의 instruction interleaving은 달라진다.
	- 하지만 `loop.s`는 `%dx`라는 thread-local register만 수정한다.
	- 각 thread의 최종 `%dx`는 여전히 -1이 된다.
	- 즉, interleaving은 달라지지만 최종 계산 결과는 달라지지 않는다.
	- race는 없다.

</details>

### 4번

이제 다른 프로그램인 `looping-race-nolock.s`를 보자. 이 프로그램은 memory address `2000`에 있는 shared variable을 사용한다. 이 shared variable을 `value`라고 부르자.

먼저 thread 1개로 실행한다고 가정하고, 프로그램을 이해하라.

```bash
./x86.py -p looping-race-nolock.s -t 1 -M 2000
```

- 실행 중 memory address `2000`, 즉 `value`는 어떻게 변하는가?
- `-c`를 사용하면 답을 확인할 수 있다.

<details>
<summary>`정답`</summary>

	- thread가 1개이고 `%bx` 초기값을 따로 지정하지 않았으므로 `%bx = 0`에서 시작한다.
	- critical section이 한 번 실행된다.
	- `mov 2000, %ax`: `value` 0을 `%ax`로 읽음.
	- `add $1, %ax`: `%ax = 1`.
	- `mov %ax, 2000`: `value = 1`.
	- 이후 `%bx`는 -1이 되고 `jgt .top` 조건이 false라 종료한다.
	- 따라서 `value`는 `0 -> 1`이 된다.

</details>

### 5번

이번에는 여러 iteration과 여러 thread로 실행한다고 가정하라.

```bash
./x86.py -p looping-race-nolock.s -t 2 -a bx=3 -M 2000
```

- 왜 각 thread는 loop를 세 번 반복하는가?
- 최종 `value` 값은 무엇인가?
- 두 thread가 shared memory를 lock 없이 수정할 때 어떤 interleaving이면 update가 사라질 수 있는지 확인하라.

<details>
<summary>`정답`</summary>

	- `-a bx=3`이 각 thread의 `%bx`를 3으로 초기화한다.
	- 각 loop 끝에서 `%bx`를 1씩 감소시키고, `jgt .top`는 `%bx > 0`일 때만 반복한다.
	- 따라서 `%bx = 3, 2, 1`에 대해 critical section이 실행되고, `%bx = 0`이 되면 종료한다.
	- 각 thread가 3번씩 increment하므로 올바른 최종값은 6.
	- 기본 interrupt interval 50에서는 thread 0이 끝난 뒤 thread 1이 실행되어 실제 최종 `value`도 6.
	- 단, interrupt가 `mov 2000,%ax`와 `mov %ax,2000` 사이에 발생하면 두 thread가 같은 old value를 읽을 수 있고, 이때 lost update가 생긴다.

</details>

### 6번

random interrupt interval을 사용한다고 가정하라.

```bash
./x86.py -p looping-race-nolock.s -t 2 -M 2000 -i 4 -r -s 0
```

다른 seed도 생각해 보라. 예를 들어 `-s 1`, `-s 2` 등이다.

- thread interleaving만 보고 최종 `value` 값을 예측할 수 있는가?
- interrupt timing이 중요한가?
- interrupt가 발생해도 안전한 위치는 어디인가?
- interrupt가 발생하면 안 되는 위치는 어디인가?
- 즉, 이 프로그램에서 critical section은 정확히 어디인가?

<details>
<summary>`정답`</summary>

	- seed 0에서는 최종 `value = 2`가 나온다.
	- 하지만 다른 seed에서는 최종값이 1이 될 수 있다. 예를 들어 `-s 1`, `-s 3`, `-s 4` 등은 lost update를 만들 수 있다.
	- 이유는 두 thread가 모두 `value=0`을 읽고 각자 `%ax=1`을 만든 뒤, 둘 다 `1`을 저장하면 increment 두 번이 아니라 한 번만 반영되기 때문이다.
	- interrupt timing은 중요하다.
	- 안전한 위치: critical section 전 또는 `mov %ax, 2000`으로 store까지 끝난 뒤.
	- 위험한 위치: 아래 세 instruction 사이, 특히 load 후 store 전.
		```asm
		mov 2000, %ax
		add $1, %ax
		mov %ax, 2000
		```
	- critical section은 위 세 instruction 전체이다.

</details>

### 7번

이번에는 fixed interrupt interval을 살펴보라.

```bash
./x86.py -p looping-race-nolock.s -a bx=1 -t 2 -M 2000 -i 1
```

- shared variable `value`의 최종 값은 무엇인가?
- `-i 2`, `-i 3` 등으로 interrupt interval을 바꾸면 어떻게 되는가?
- 어떤 interrupt interval에서 프로그램이 "올바른" 답을 내는가?

<details>
<summary>`정답`</summary>

	- `%bx=1`이면 각 thread는 critical section을 한 번씩 실행한다.
	- 올바른 최종값은 2.
	- `-i 1`에서는 두 thread가 모두 old value 0을 읽고 각각 1을 저장하므로 최종 `value = 1`.
	- `-i 2`도 critical section 중간에서 switch되어 lost update가 생기므로 최종 `value = 1`.
	- `-i 3`부터는 이 예제에서 최종 `value = 2`가 나온다.
	- 테스트한 fixed interval 기준:
		- `i=1,2`: wrong, final 1.
		- `i=3,4,5,...`: bx=1인 이 짧은 경우에는 final 2.
	- 핵심은 interrupt가 read-add-write critical section 중간에 끼어드는지 여부다.

</details>

### 8번

같은 실험을 더 많은 loop iteration으로 반복한다고 가정하라. 예를 들어 `bx=100`으로 설정한다.

```bash
./x86.py -p looping-race-nolock.s -a bx=100 -t 2 -M 2000
```

- 어떤 interrupt interval(`-i`)에서 올바른 결과가 나오는가?
- 어떤 interval의 결과가 예상과 다르게 느껴지는가?
- 반복 횟수가 많아질수록 race가 드러날 가능성이 어떻게 달라지는지 생각해 보라.

<details>
<summary>`정답`</summary>

	- `%bx=100`, thread 2개이면 올바른 최종 `value`는 200이다.
	- 테스트 결과 예:
		- `-i 1`: final 100.
		- `-i 2`: final 100.
		- `-i 3`: final 200.
		- `-i 4`: final 150.
		- `-i 5`: final 160.
		- `-i 6`: final 200.
		- `-i 9`, `12`, `15`, `18`, `21`, `30`: final 200.
		- `-i 50`: final 164.
		- `-i 100`: final 166.
		- `-i 1000`: final 200.
	- critical section이 3 instruction이므로, fixed interrupt가 3 instruction boundary에 맞으면 안전해지는 경우가 많다.
	- 반대로 interrupt interval이 deterministic이어도 critical section 중간에 반복적으로 끼어들면 계속 lost update가 발생한다.
	- 반복 횟수가 많아질수록 race가 드러날 기회가 많아지고, 최종값이 200보다 작아질 가능성이 커진다.
	- 놀라운 점은 "interrupt가 자주 발생한다" 자체보다 "어느 instruction 사이에서 발생하느냐"가 더 중요하다는 것이다.

</details>

### 9번

마지막 프로그램인 `wait-for-me.s`를 보자. 다음 실행을 가정하라.

```bash
./x86.py -p wait-for-me.s -a ax=1,ax=0 -R ax -M 2000
```

이 설정은 thread 0의 `%ax`를 1로, thread 1의 `%ax`를 0으로 초기화하고, `%ax`와 memory address `2000`을 추적한다.

- 이 코드는 어떻게 동작해야 하는가?
- memory location `2000`은 두 thread 사이에서 어떤 용도로 사용되는가?
- 최종적으로 memory location `2000`의 값은 무엇인가?

<details>
<summary>`정답`</summary>

	- `%ax=1`인 thread는 signaller, `%ax=0`인 thread는 waiter이다.
	- 이 입력에서는 thread 0이 signaller이고 thread 1이 waiter.
	- thread 0은 `mov $1, 2000`으로 memory location 2000을 1로 만든 뒤 종료한다.
	- thread 1은 location 2000이 1이 될 때까지 loop에서 기다리다가, 1을 보면 loop를 빠져나와 halt한다.
	- memory location 2000은 "signal flag" 역할을 한다.
	- 최종값은 1.

</details>

### 10번

이번에는 입력 값을 반대로 바꾼다고 가정하라.

```bash
./x86.py -p wait-for-me.s -a ax=0,ax=1 -R ax -M 2000
```

- 두 thread는 어떻게 동작하는가?
- thread 0은 무엇을 하고 있는가?
- interrupt interval을 바꾸면, 예를 들어 `-i 1000`으로 하거나 random interval을 사용하면 trace 결과가 어떻게 달라지는가?
- 이 프로그램은 CPU를 효율적으로 사용하고 있는가?

<details>
<summary>`정답`</summary>

	- 이 입력에서는 thread 0이 waiter이고 thread 1이 signaller이다.
	- thread 0은 먼저 실행되면 memory location 2000이 1이 될 때까지 busy-wait loop를 돈다.
	- 기본 interval에서는 thread 0이 한동안 spin하다가 interrupt로 thread 1에게 CPU가 넘어간다.
	- thread 1이 `mov $1, 2000`을 실행하면 flag가 1이 되고, 이후 thread 0은 loop를 빠져나와 종료한다.
	- 최종 memory location 2000 값은 1.
	- `-i 1000`처럼 interrupt interval이 크면 waiter가 훨씬 오래 CPU를 낭비하며 spin한다.
	- random interval이면 signaller가 언제 실행되는지에 따라 spin 시간이 달라진다.
	- 이 프로그램은 CPU를 효율적으로 사용하지 않는다. 조건이 바뀔 때까지 sleep하지 않고 busy-wait하기 때문이다.

</details>

## 눈으로 풀 때의 추적 팁

- 각 thread는 자기 register set을 가진다. `%ax`, `%bx`, `%cx`, `%dx`는 thread별로 독립이다.
- `-M 2000`으로 추적하는 memory address `2000`은 모든 thread가 공유한다.
- race 여부는 "shared memory에 대한 read-modify-write 중간에 다른 thread가 끼어들 수 있는가"를 보면 된다.
- critical section은 shared state를 읽고, 계산하고, 다시 쓰는 instruction 묶음이다.
- register만 다루는 코드는 interleaving이 바뀌어도 보통 shared-memory race가 없다.
