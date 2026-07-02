# 12강 HW 2 - Thread API / Helgrind

출처: OSTEP Chapter 27, *Interlude: Thread API* 하단 Homework (Code)

이 과제의 목적은 `pthread` 프로그램에서 data race, lock-order deadlock, busy-wait signaling 문제를 읽고, `helgrind`가 어떤 종류의 문제를 찾아내는지 이해하는 것이다.

## 파일

- `main-race.c`: 단순 data race 예제
- `main-deadlock.c`: lock acquisition order가 뒤집힌 deadlock 예제
- `main-deadlock-global.c`: global lock으로 deadlock을 막는 변형
- `main-signal.c`: shared flag로 parent/child signaling을 구현한 비효율적 예제
- `main-signal-cv.c`: condition variable로 signaling을 구현한 예제
- `common_threads.h`: pthread wrapper helper
- `Makefile`: 예제 build rule

## Build / Helgrind

```bash
cd 12/HW/threads-api
make
valgrind --tool=helgrind ./main-race
valgrind --tool=helgrind ./main-deadlock
valgrind --tool=helgrind ./main-deadlock-global
valgrind --tool=helgrind ./main-signal
valgrind --tool=helgrind ./main-signal-cv
```

## Source Code

### `main-race.c`

```c
#include <stdio.h>

#include "common_threads.h"

int balance = 0;

void* worker(void* arg) {
    balance++; // unprotected access
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p;
    Pthread_create(&p, NULL, worker, NULL);
    balance++; // unprotected access
    Pthread_join(p, NULL);
    return 0;
}
```

### `main-deadlock.c`

```c
#include <stdio.h>

#include "common_threads.h"

pthread_mutex_t m1 = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t m2 = PTHREAD_MUTEX_INITIALIZER;

void* worker(void* arg) {
    if ((long long) arg == 0) {
        Pthread_mutex_lock(&m1);
        Pthread_mutex_lock(&m2);
    } else {
        Pthread_mutex_lock(&m2);
        Pthread_mutex_lock(&m1);
    }
    Pthread_mutex_unlock(&m1);
    Pthread_mutex_unlock(&m2);
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p1, p2;
    Pthread_create(&p1, NULL, worker, (void *) (long long) 0);
    Pthread_create(&p2, NULL, worker, (void *) (long long) 1);
    Pthread_join(p1, NULL);
    Pthread_join(p2, NULL);
    return 0;
}
```

### `main-deadlock-global.c`

```c
#include <stdio.h>

#include "common_threads.h"

pthread_mutex_t g = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t m1 = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t m2 = PTHREAD_MUTEX_INITIALIZER;

void* worker(void* arg) {
    Pthread_mutex_lock(&g);
    if ((long long) arg == 0) {
        Pthread_mutex_lock(&m1);
        Pthread_mutex_lock(&m2);
    } else {
        Pthread_mutex_lock(&m2);
        Pthread_mutex_lock(&m1);
    }
    Pthread_mutex_unlock(&m1);
    Pthread_mutex_unlock(&m2);
    Pthread_mutex_unlock(&g);
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p1, p2;
    Pthread_create(&p1, NULL, worker, (void *) (long long) 0);
    Pthread_create(&p2, NULL, worker, (void *) (long long) 1);
    Pthread_join(p1, NULL);
    Pthread_join(p2, NULL);
    return 0;
}
```

### `main-signal.c`

```c
#include <stdio.h>

#include "common_threads.h"

int done = 0;

void* worker(void* arg) {
    printf("this should print first\n");
    done = 1;
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p;
    Pthread_create(&p, NULL, worker, NULL);
    while (done == 0)
        ;
    printf("this should print last\n");
    return 0;
}
```

### `main-signal-cv.c`

```c
#include <stdio.h>

#include "common_threads.h"

typedef struct __synchronizer_t {
    pthread_mutex_t lock;
    pthread_cond_t cond;
    int done;
} synchronizer_t;

synchronizer_t s;

void signal_init(synchronizer_t *s) {
    Pthread_mutex_init(&s->lock, NULL);
    Pthread_cond_init(&s->cond, NULL);
    s->done = 0;
}

void signal_done(synchronizer_t *s) {
    Pthread_mutex_lock(&s->lock);
    s->done = 1;
    Pthread_cond_signal(&s->cond);
    Pthread_mutex_unlock(&s->lock);
}

void signal_wait(synchronizer_t *s) {
    Pthread_mutex_lock(&s->lock);
    while (s->done == 0)
        Pthread_cond_wait(&s->cond, &s->lock);
    Pthread_mutex_unlock(&s->lock);
}

void* worker(void* arg) {
    printf("this should print first\n");
    signal_done(&s);
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p;
    signal_init(&s);
    Pthread_create(&p, NULL, worker, NULL);
    signal_wait(&s);
    printf("this should print last\n");
    return 0;
}
```

## 문제

### 1번

먼저 `main-race.c`를 build하라. 코드를 살펴보면 명백한 data race를 볼 수 있다. 이제 다음과 같이 Helgrind를 실행한다고 가정하라.

```bash
valgrind --tool=helgrind ./main-race
```

- Helgrind는 race를 어떻게 보고하는가?
- 올바른 code line을 가리키는가?
- 그 밖에 어떤 정보를 제공하는가?

<details>
<summary>`정답`</summary>

	- `balance`가 두 thread에서 lock 없이 접근된다.
	- worker thread: `main-race.c:8`의 `balance++`.
	- main thread: `main-race.c:15`의 `balance++`.
	- `balance++`는 read-modify-write라 atomic하지 않고, 두 thread가 동시에 접근하면 data race가 된다.
	- Helgrind는 보통 "Possible data race" 또는 "data race" 형식으로 보고하고, 충돌하는 두 access의 stack trace를 보여준다.
	- 또한 충돌 address가 전역 변수 `balance` 근처임을 보여주거나, read/write size와 lock held 여부를 함께 보여준다.
	- 따라서 문제 line을 제대로 가리키는 편이다.

</details>

### 2번

문제를 일으키는 line 중 하나를 제거하면 어떻게 되는가? 그 다음 shared variable update 중 하나에만 lock을 추가하고, 마지막으로 두 update 모두에 lock을 추가해 보라.

- 각 경우 Helgrind는 무엇을 보고하는가?

<details>
<summary>`정답`</summary>

	- `balance++` 중 하나를 제거하면 shared variable에 대한 concurrent conflicting access가 사라져 race가 보고되지 않는다.
	- 한쪽 update에만 lock을 추가하면 여전히 race가 보고된다.
		- 이유: 한 thread는 lock을 잡고 접근하지만, 다른 thread는 같은 variable을 lock 없이 접근한다.
		- shared variable을 보호하려면 모든 access가 같은 lock discipline을 따라야 한다.
	- 두 update 모두 같은 mutex로 감싸면 Helgrind는 race를 보고하지 않는다.
	- 핵심: lock은 "어떤 코드 일부에 붙이는 장식"이 아니라, 해당 shared state의 모든 접근을 일관되게 보호하는 규칙이다.

</details>

### 3번

이제 `main-deadlock.c`를 보라. 이 코드는 deadlock 문제가 있다.

- 어떤 문제가 있는지 코드만 보고 설명해 보라.

<details>
<summary>`정답`</summary>

	- thread 0은 `m1 -> m2` 순서로 lock을 잡는다.
	- thread 1은 `m2 -> m1` 순서로 lock을 잡는다.
	- 가능한 interleaving:
		- thread 0이 `m1`을 획득.
		- thread 1이 `m2`를 획득.
		- thread 0은 `m2`를 기다림.
		- thread 1은 `m1`을 기다림.
	- 서로 상대가 가진 lock을 기다리므로 circular wait가 생긴다.
	- 따라서 lock acquisition order가 일관되지 않은 것이 핵심 문제다.

</details>

### 4번

이제 `main-deadlock`에 Helgrind를 실행한다고 가정하라.

```bash
valgrind --tool=helgrind ./main-deadlock
```

- Helgrind는 무엇을 보고하는가?

<details>
<summary>`정답`</summary>

	- Helgrind는 보통 lock order violation을 보고한다.
	- 즉, 한 실행 경로에서는 `m1`을 잡은 뒤 `m2`를 잡고, 다른 실행 경로에서는 `m2`를 잡은 뒤 `m1`을 잡는다고 알려준다.
	- 실제 실행이 항상 hang한다는 뜻은 아니다.
	- 하지만 어떤 interleaving에서는 circular wait가 가능하므로 deadlock 가능성을 경고하는 것이다.
	- stack trace는 `main-deadlock.c:10-14` 근처의 lock acquisition을 가리킨다.

</details>

### 5번

이제 `main-deadlock-global.c`에 Helgrind를 실행한다고 가정하라.

```bash
valgrind --tool=helgrind ./main-deadlock-global
```

- 이 코드는 `main-deadlock.c`와 같은 문제가 있는가?
- Helgrind가 같은 error를 보고해야 하는가?
- 이것이 Helgrind 같은 도구에 대해 무엇을 말해 주는가?

<details>
<summary>`정답`</summary>

	- 실제 program logic만 보면 `main-deadlock-global.c`는 같은 deadlock 문제가 없다.
	- 이유: 두 thread 모두 `m1`/`m2`를 잡기 전에 global mutex `g`를 먼저 잡는다.
	- `g` 때문에 두 thread가 동시에 내부 lock acquisition sequence에 들어갈 수 없다.
	- 따라서 thread 0과 thread 1의 `m1/m2` 순서가 다르더라도 실제 circular wait는 발생하지 않는다.
	- 그러나 Helgrind는 여전히 lock order violation을 보고할 수 있다.
	- 도구는 보수적으로 lock ordering graph를 보고, `m1 -> m2`와 `m2 -> m1`이라는 cycle을 감지하기 때문이다.
	- 이는 false positive의 예다.
	- 결론: Helgrind 같은 도구는 매우 유용하지만, 결과를 맹신하지 말고 code의 higher-level invariant도 함께 봐야 한다.

</details>

### 6번

다음으로 `main-signal.c`를 보라. 이 코드는 child가 끝났음을 알리기 위해 `done` 변수를 사용하고, parent는 그때까지 기다린다.

- 왜 이 코드는 비효율적인가?
- child thread가 오래 걸린다면 parent는 시간을 어디에 쓰는가?

<details>
<summary>`정답`</summary>

	- parent는 `while (done == 0) ;`에서 busy-wait한다.
	- 즉, 조건이 바뀔 때까지 sleep하지 않고 CPU를 계속 사용한다.
	- child가 오래 걸릴수록 parent는 아무 일도 하지 않으면서 CPU cycle을 낭비한다.
	- 이 방식은 responsiveness나 throughput 측면에서 좋지 않다.
	- OS scheduler 입장에서도 실제로는 기다리기만 하는 thread가 runnable 상태로 CPU를 소비한다.

</details>

### 7번

이제 `main-signal`에 Helgrind를 실행한다고 가정하라.

```bash
valgrind --tool=helgrind ./main-signal
```

- Helgrind는 무엇을 보고하는가?
- 이 코드는 correct한가?

<details>
<summary>`정답`</summary>

	- Helgrind는 `done`에 대한 data race를 보고한다.
	- worker thread는 `main-signal.c:9`에서 `done = 1`을 수행한다.
	- main thread는 `main-signal.c:16`에서 `done == 0`을 반복해서 읽는다.
	- 두 access 모두 mutex 없이 수행된다.
	- 따라서 pthread memory model 관점에서 이 코드는 correct하지 않다.
	- 실제로 어떤 machine에서는 원하는 순서로 출력될 수 있지만, compiler optimization, memory visibility, scheduling에 따라 안전하다고 보장할 수 없다.
	- 비효율적일 뿐 아니라 synchronization 방식도 잘못된 예다.

</details>

### 8번

이제 약간 수정된 `main-signal-cv.c`를 보라. 이 version은 condition variable과 관련 lock을 사용해 signaling을 구현한다.

- 왜 이 code가 이전 version보다 나은가?
- correctness 때문인가, performance 때문인가, 아니면 둘 다인가?

<details>
<summary>`정답`</summary>

	- `done`은 mutex로 보호된다.
	- parent는 `while (s->done == 0)` 안에서 `pthread_cond_wait()`로 sleep한다.
	- `pthread_cond_wait()`는 lock release와 sleep을 atomic하게 처리하고, 깨어날 때 lock을 다시 획득한다.
	- child는 lock을 잡고 `done = 1`로 바꾼 뒤 `pthread_cond_signal()`로 parent를 깨운다.
	- correctness 측면에서 좋다:
		- shared state가 lock으로 보호된다.
		- lost wakeup과 spurious wakeup을 `while` pattern으로 안전하게 다룬다.
	- performance 측면에서도 좋다:
		- parent가 busy-wait하지 않고 sleep하므로 CPU를 낭비하지 않는다.
	- 따라서 correctness와 performance 둘 다 개선된다.

</details>

### 9번

다시 Helgrind를 `main-signal-cv`에 실행한다고 가정하라.

```bash
valgrind --tool=helgrind ./main-signal-cv
```

- Helgrind는 error를 보고하는가?

<details>
<summary>`정답`</summary>

	- 일반적으로 Helgrind는 error를 보고하지 않는다.
	- `done`은 mutex로 보호되고, condition variable wait/signal도 pthread pattern에 맞게 사용된다.
	- `while` loop로 condition을 재검사하므로 spurious wakeup에도 안전하다.
	- 따라서 이 version이 `main-signal.c`보다 올바른 signaling 구현이다.

</details>

## 핵심 요약

- Data race는 shared variable에 대한 conflicting access가 lock 없이 발생할 때 생긴다.
- Shared state를 보호하려면 모든 access가 같은 lock discipline을 따라야 한다.
- Deadlock은 lock order가 일관되지 않을 때 생길 수 있다.
- Helgrind는 race와 lock-order violation을 잘 찾지만, 보수적 분석 때문에 false positive도 가능하다.
- Thread 간 signaling은 flag spin보다 condition variable + mutex pattern이 correctness/performance 모두에서 낫다.
