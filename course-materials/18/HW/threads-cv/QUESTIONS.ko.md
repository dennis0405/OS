# 18강 HW - Condition Variables (`threads-cv`)

출처: OSTEP Chapter 30, *Condition Variables* 하단 Homework.

이 과제는 bounded buffer producer/consumer 문제를 여러 condition variable 구현으로 실험하는 것이다. 핵심은 `if`가 아니라 `while`로 조건을 재검사해야 하는 이유, producer와 consumer가 같은 CV를 공유할 때 생기는 잘못된 wake-up, 그리고 lock을 놓고 shared buffer를 만지면 왜 race가 생기는지 이해하는 것이다.

## 파일

- `Makefile`: 4개 실행 파일 빌드 규칙
- `README.md`: 과제 설명과 sleep string 사용법
- `common.h`, `common_threads.h`: helper macro
- `pc-header.h`: bounded buffer 전역 상태
- `main-header.h`: trace/sleep string helper
- `main-common.c`: argument parsing, thread 생성, EOS 삽입
- `main-two-cvs-while.c`: 정답 구현. `fill`, `empty` 두 CV와 `while` 재검사 사용
- `main-one-cv-while.c`: 단일 CV와 `while` 사용
- `main-two-cvs-if.c`: 두 CV를 쓰지만 `if` 사용
- `main-two-cvs-while-extra-unlock.c`: 두 CV와 `while`를 쓰지만 `do_fill()`/`do_get()` 전 lock을 풀어 버리는 잘못된 버전

## 실행 예시

```bash
cd 18/HW/threads-cv
make
./main-two-cvs-while -l 3 -m 2 -p 1 -c 1 -v
./main-two-cvs-while -p 1 -c 3 -m 1 -C 0,0,0,1,0,0,0:0,0,0,1,0,0,0:0,0,0,1,0,0,0 -l 10 -t
./main-one-cv-while -p 1 -c 2 -m 1 -l 3 -P 0,0,0,0,0,0,1
./main-two-cvs-if -p 1 -c 2 -m 1 -l 1
```

자주 쓰는 flag:

- `-l`: producer 하나가 생산할 item 수
- `-m`: shared buffer 크기
- `-p`: producer 수
- `-c`: consumer 수
- `-P`: producer sleep string. 각 producer는 `:`로 구분하고, 각 sleep point는 `,`로 구분한다.
- `-C`: consumer sleep string
- `-v`: trace 출력
- `-t`: 전체 실행 시간 출력

sleep point:

- producer: `p0` loop 시작 전, `p1` lock 획득 직후, `p2` full 검사, `p3` wait에서 깨어난 뒤, `p4` fill 후, `p5` signal 후, `p6` unlock 후
- consumer: `c0` loop 시작 전, `c1` lock 획득 직후, `c2` empty 검사, `c3` wait에서 깨어난 뒤, `c4` get 후, `c5` signal 후, `c6` unlock 후

아래 실험 수치는 이 머신에서 측정한 대표값이다. thread scheduling에 따라 약간 달라질 수 있다.

## Source Code

### `pc-header.h`

```c
#define MAX_THREADS (100)

int producers = 1;
int consumers = 1;

int *buffer;
int max;

int use_ptr  = 0;
int fill_ptr = 0;
int num_full = 0;

int loops;

#define EMPTY         (-2)
#define END_OF_STREAM (-1)
```

### `main-two-cvs-while.c` 핵심

```c
pthread_cond_t empty  = PTHREAD_COND_INITIALIZER;
pthread_cond_t fill   = PTHREAD_COND_INITIALIZER;
pthread_mutex_t m     = PTHREAD_MUTEX_INITIALIZER;

void *producer(void *arg) {
    int id = (int) arg;
    int base = id * loops;
    int i;
    for (i = 0; i < loops; i++) {   p0;
        Mutex_lock(&m);             p1;
        while (num_full == max) {   p2;
            Cond_wait(&empty, &m);  p3;
        }
        do_fill(base + i);          p4;
        Cond_signal(&fill);         p5;
        Mutex_unlock(&m);           p6;
    }
    return NULL;
}

void *consumer(void *arg) {
    int id = (int) arg;
    int tmp = 0;
    int consumed_count = 0;
    while (tmp != END_OF_STREAM) { c0;
        Mutex_lock(&m);            c1;
        while (num_full == 0) {    c2;
            Cond_wait(&fill, &m);  c3;
        }
        tmp = do_get();            c4;
        Cond_signal(&empty);       c5;
        Mutex_unlock(&m);          c6;
        consumed_count++;
    }
    return (void *) (long long) (consumed_count - 1);
}
```

### `main-one-cv-while.c` 차이

```c
pthread_cond_t cv = PTHREAD_COND_INITIALIZER;
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;

// producer waits/signals cv
while (num_full == max) {
    Cond_wait(&cv, &m);
}
do_fill(base + i);
Cond_signal(&cv);

// consumer also waits/signals cv
while (num_full == 0) {
    Cond_wait(&cv, &m);
}
tmp = do_get();
Cond_signal(&cv);
```

### `main-two-cvs-if.c` 차이

```c
if (num_full == max) {
    Cond_wait(&empty, &m);
}
do_fill(base + i);

if (num_full == 0) {
    Cond_wait(&fill, &m);
}
tmp = do_get();
```

`if`는 wait에서 깨어난 뒤 조건을 다시 검사하지 않는다.

### `main-two-cvs-while-extra-unlock.c` 차이

```c
while (num_full == max) {
    Cond_wait(&empty, &m);
}
Mutex_unlock(&m);
do_fill(base + i);
Mutex_lock(&m);
Cond_signal(&fill);
Mutex_unlock(&m);

while (num_full == 0) {
    Cond_wait(&fill, &m);
}
Mutex_unlock(&m);
tmp = do_get();
Mutex_lock(&m);
Cond_signal(&empty);
Mutex_unlock(&m);
```

조건 검사는 lock으로 보호하지만 실제 buffer 변경은 lock 밖에서 수행한다.

## 문제 1

첫 질문은 정상 동작하는 `main-two-cvs-while.c`에 집중한다. 먼저 코드를 공부하라. 프로그램을 실행하면 어떤 일이 일어날지 이해했는가?

<details>
<summary>정답/해설</summary>
	`main-two-cvs-while.c`는 bounded buffer의 표준 해법이다.
	
	- producer는 buffer가 full이면 `empty` CV에서 기다린다.
	- consumer는 buffer가 empty이면 `fill` CV에서 기다린다.
	- wait 조건은 반드시 `while`로 감싼다.
	- `pthread_cond_wait()`는 잠들 때 mutex를 원자적으로 놓고, 깨어나면 다시 mutex를 잡은 상태로 반환한다.
	- `num_full`, `fill_ptr`, `use_ptr`, `buffer` 변경은 모두 mutex `m`으로 보호된다.
	
	따라서 여러 producer/consumer가 있어도 buffer overflow나 underflow 없이 진행되어야 한다.
</details>

## 문제 2

producer 하나와 consumer 하나로 실행하고, producer가 몇 개의 값을 생산하게 하라. buffer 크기 1에서 시작해 점점 키워 보라. buffer가 커지면 코드 동작은 어떻게 바뀌는가? `-m 10`, `-l 100` 같은 설정에서 consumer sleep string을 기본값에서 `-C 0,0,0,0,0,0,1`로 바꾸면 `num_full`이 어떻게 될 것으로 예상하는가?

<details>
<summary>정답/해설</summary>
	consumer sleep이 없으면 이 환경에서는 producer와 consumer가 번갈아 실행되어 `num_full`의 최대값이 대체로 1에 머물렀다. consumer가 `c6`에서 1초 쉬면, consumer가 item을 꺼내고 unlock한 뒤 쉬는 동안 producer가 앞서 나가 buffer를 채운다.
	
	`-p 1 -c 1 -l 20 -v` 기준 관찰:
	
	```text
	mode                  m=1   m=3   m=10
	no sleep max NF        1     1     1
	-C ... c6=1 max NF     1     3     10
	```
	
	따라서 `-m 10 -l 100 -C 0,0,0,0,0,0,1`에서는 `num_full`이 최대 10까지 올라갈 것으로 예측할 수 있다. buffer가 커질수록 producer가 consumer보다 더 많이 앞서 나갈 수 있지만, `num_full`은 항상 `max`를 넘지 않는다.
</details>

## 문제 3

가능하다면 Mac과 Linux 같은 서로 다른 시스템에서 코드를 실행해 보라. 시스템별로 다른 동작을 보는가?

<details>
<summary>정답/해설</summary>
	이 환경에서는 Linux에서만 실행했다. 정상 구현인 `main-two-cvs-while`의 correctness는 OS scheduling 차이에 의존하면 안 된다. 다만 trace 순서와 timing은 scheduler, CPU 수, pthread 구현, timer granularity에 따라 달라질 수 있다.
	
	관찰 포인트:
	
	- 출력 interleaving은 시스템마다 달라질 수 있다.
	- `Total time`은 sleep/timer 구현과 scheduling에 따라 조금 달라질 수 있다.
	- 잘못된 구현(`if`, 단일 CV, extra unlock)은 시스템에 따라 더 자주 또는 덜 자주 실패할 수 있다.
</details>

## 문제 4

timing을 보자. producer 1개, consumer 3개, shared buffer 크기 1, 각 consumer가 `c3`에서 1초 멈추는 다음 실행은 얼마나 걸릴 것으로 예상하는가?

```bash
./main-two-cvs-while -p 1 -c 3 -m 1 \
  -C 0,0,0,1,0,0,0:0,0,0,1,0,0,0:0,0,0,1,0,0,0 \
  -l 10 -v -t
```

<details>
<summary>정답/해설</summary>
	이 환경에서 `-v`를 제외하고 같은 sleep string으로 측정한 결과:
	
	```text
	Total time: 12.76 seconds
	```
	
	`c3`는 consumer가 `Cond_wait(&fill, &m)`에서 깨어난 뒤, mutex를 다시 잡은 상태에서 실행된다. 따라서 consumer가 `c3`에서 1초 자는 동안 producer와 다른 consumer가 같은 lock을 잡지 못한다. sleep이 critical section 안에 들어온 효과가 나므로 전체 시간이 길어진다.
</details>

## 문제 5

이제 shared buffer 크기를 3으로 바꾸라(`-m 3`). 전체 시간에 차이가 있는가?

<details>
<summary>정답/해설</summary>
	같은 조건에서 `-m 3`으로 바꾼 측정:
	
	```text
	Total time: 11.02 seconds
	```
	
	buffer가 1에서 3으로 커지면 producer가 조금 더 앞서 생산할 수 있어 약간 빨라질 수 있다. 하지만 consumer의 `c3` sleep은 여전히 lock을 잡은 상태에서 발생하므로, buffer를 키워도 병목이 완전히 사라지지는 않는다.
</details>

## 문제 6

이번에는 sleep 위치를 `c6`으로 바꾸라. 이는 consumer가 queue에서 item을 꺼낸 뒤 어떤 작업을 수행하는 상황을 모델링한다. 다시 single-entry buffer를 사용하면 시간은 얼마로 예상되는가?

```bash
./main-two-cvs-while -p 1 -c 3 -m 1 \
  -C 0,0,0,0,0,0,1:0,0,0,0,0,0,1:0,0,0,0,0,0,1 \
  -l 10 -v -t
```

<details>
<summary>정답/해설</summary>
	측정 결과:
	
	```text
	Total time: 5.00 seconds
	```
	
	`c6`는 mutex unlock 이후다. consumer가 item을 꺼낸 뒤 lock을 놓고 작업하는 상황이므로, producer와 다른 consumer가 동시에 진행할 수 있다. consumer 3개가 작업을 나눠 처리하므로 `c3` sleep보다 훨씬 짧다.
</details>

## 문제 7

마지막으로 buffer 크기를 다시 3으로 바꾸라(`-m 3`). 이제 시간은 어떻게 될 것으로 예상되는가?

<details>
<summary>정답/해설</summary>
	측정 결과:
	
	```text
	Total time: 5.01 seconds
	```
	
	`c6` sleep은 lock 밖에서 발생하므로 buffer 크기 1에서도 이미 충분히 병렬성이 나온다. buffer를 3으로 키워도 이 실험에서는 총 시간이 거의 변하지 않았다.
</details>

## 문제 8

이제 `main-one-cv-while.c`를 보라. producer 1개, consumer 1개, buffer 크기 1이라고 할 때, 이 코드에 문제를 일으키는 sleep string을 구성할 수 있는가?

<details>
<summary>정답/해설</summary>
	1 producer / 1 consumer / buffer 1에서는 단일 CV라도 문제를 일으키기 어렵다. producer가 signal하면 기다리는 쪽은 consumer뿐이고, consumer가 signal하면 기다리는 쪽은 producer뿐이다. 또한 `while`을 사용하므로 깨어난 뒤 조건을 다시 검사한다.
	
	몇 가지 sleep string을 넣어도 정상 종료했다.
	
	```text
	./main-one-cv-while -p 1 -c 1 -m 1 -l 3
	./main-one-cv-while -p 1 -c 1 -m 1 -l 3 -P 1,0,0,0,0,0,0
	./main-one-cv-while -p 1 -c 1 -m 1 -l 3 -C 1,0,0,0,0,0,0
	```
	
	단일 CV의 문제는 "누구를 깨웠는지 구분할 수 없다"는 점인데, 이 구성에서는 깨울 상대가 사실상 하나뿐이다.
</details>

## 문제 9

consumer 수를 2로 바꾸라. producer와 consumer sleep string을 구성해서 코드에 문제를 일으킬 수 있는가?

<details>
<summary>정답/해설</summary>
	2 consumer부터는 단일 CV의 문제가 드러날 수 있다. consumer가 item을 꺼낸 뒤 signal해야 하는 대상은 보통 producer인데, 단일 CV에서는 다른 consumer가 깨어날 수 있다. 그 consumer는 buffer가 비어 있음을 보고 다시 잠들고, producer가 계속 잠든 상태로 남으면 전체가 멈출 수 있다.
	
	이 환경에서 다음 명령은 10초 timeout 안에 끝나지 않았다.
	
	```bash
	./main-one-cv-while -p 1 -c 2 -m 1 -l 3 \
	  -P 0,0,0,0,0,0,1 \
	  -C 0,0,0,0,0,0,0:0,0,0,0,0,0,0
	```
	
	핵심 원인은 하나의 CV가 `empty`와 `fill` 두 조건을 섞어서 표현한다는 점이다. `while`은 잘못 깨어난 thread의 안전성은 지켜 주지만, 잘못된 종류의 thread만 깨우는 상황을 막지는 못한다.
</details>

## 문제 10

`main-two-cvs-if.c`를 보라. 이 코드에서 문제를 일으킬 수 있는가? consumer가 하나인 경우와 둘 이상인 경우를 각각 고려하라.

<details>
<summary>정답/해설</summary>
	`if`는 wait에서 깨어난 뒤 조건을 재검사하지 않는다. Mesa-style condition variable에서는 signal을 받은 thread가 즉시 실행되는 것이 아니라, mutex를 다시 얻을 때까지 다른 thread가 상태를 바꿀 수 있다. 따라서 `if`는 안전하지 않다.
	
	consumer 1개라도 producer가 2개이면 문제가 생겼다.
	
	```bash
	./main-two-cvs-if -p 2 -c 1 -m 1 -l 2
	```
	
	관찰:
	
	```text
	error: tried to fill a non-empty buffer
	```
	
	consumer 2개에서도 문제가 생겼다.
	
	```bash
	./main-two-cvs-if -p 1 -c 2 -m 1 -l 1
	```
	
	관찰:
	
	```text
	error: tried to get an empty buffer
	```
	
	정답 구현이 `while`을 쓰는 이유가 여기에 있다. wait에서 깨어나도 조건이 여전히 참이라는 보장이 없으므로, lock을 다시 잡은 뒤 반드시 조건을 재검사해야 한다.
</details>

## 문제 11

마지막으로 `main-two-cvs-while-extra-unlock.c`를 보라. `put` 또는 `get`을 수행하기 전에 lock을 풀면 어떤 문제가 생기는가? sleep string으로 이런 문제를 안정적으로 만들 수 있는가? 어떤 나쁜 일이 일어날 수 있는가?

<details>
<summary>정답/해설</summary>
	문제는 조건 검사와 실제 buffer 변경이 atomic하지 않게 분리된다는 점이다.
	
	```c
	while (num_full == max)
	    Cond_wait(&empty, &m);
	Mutex_unlock(&m);
	do_fill(base + i);
	```
	
	위 코드에서는 producer가 "buffer가 비어 있다"고 확인한 뒤 lock을 풀고, 그 사이 다른 producer도 같은 확인을 통과할 수 있다. 그러면 둘이 같은 slot을 채우거나 `num_full`을 깨뜨릴 수 있다. consumer 쪽도 마찬가지로 둘이 같은 item을 꺼내거나 empty slot에서 get하려 할 수 있다.
	
	나쁜 결과:
	
	- `error: tried to fill a non-empty buffer`
	- `error: tried to get an empty buffer`
	- item 중복 소비 또는 손실
	- `num_full`, `fill_ptr`, `use_ptr` 불일치
	- 드문 hang
	
	sleep string만으로는 이 race를 항상 안정적으로 재현하기 어렵다. sleep point가 `do_fill()`/`do_get()` 바로 전의 작은 race window 안에 있지 않기 때문이다. 하지만 correctness 관점에서는 이미 잘못된 코드다. shared buffer 상태를 읽고 변경하는 전체 구간은 같은 mutex 안에 있어야 한다.
</details>

## 핵심 요약

- condition variable wait는 항상 `while`로 조건을 재검사해야 한다.
- producer와 consumer는 서로 다른 조건을 기다리므로 `empty`, `fill`처럼 별도 CV를 쓰는 것이 안전하다.
- 단일 CV는 여러 producer/consumer가 있을 때 잘못된 종류의 thread를 깨워 progress 문제를 만들 수 있다.
- sleep이 lock 안에서 발생하면 전체 실행이 직렬화된다.
- sleep이 lock 밖에서 발생하면 실제 작업이 병렬화될 수 있다.
- 조건 검사와 buffer 변경은 같은 mutex 아래에서 atomic하게 이어져야 한다.
