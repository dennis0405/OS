# 16강 HW - Semaphores

출처: OSTEP Chapter 31, *Semaphores* 하단 Homework.

이 과제는 semaphore를 이용해 고전적인 synchronization 문제를 해결하는 연습이다. 핵심은 semaphore의 초기값이 어떤 의미인지, `wait(P)`와 `post(V)`의 순서가 어떤 happens-before 관계를 만드는지, 그리고 단순 mutual exclusion과 starvation-free progress가 어떻게 다른지 구분하는 것이다.

## 파일

- `README.md`: 컴파일/실행 방법
- `common_threads.h`: pthread/semaphore helper macro
- `fork-join.c`: parent가 child 완료를 기다리는 fork/join 문제
- `rendezvous.c`: 두 thread가 서로 rendezvous point 도착을 기다리는 문제
- `barrier.c`: N개 thread용 barrier 구현 문제
- `reader-writer.c`: starvation을 고려하지 않는 reader-writer lock 문제
- `reader-writer-nostarve.c`: starvation을 고려하는 reader-writer lock 문제
- `mutex-nostarve.c`: starvation 없는 mutex를 직접 만드는 문제

## 실행 예시

```bash
cd 16/HW/threads-sema
gcc -o fork-join fork-join.c -Wall -pthread
gcc -o rendezvous rendezvous.c -Wall -pthread
gcc -o barrier barrier.c -Wall -pthread
gcc -o reader-writer reader-writer.c -Wall -pthread
gcc -o reader-writer-nostarve reader-writer-nostarve.c -Wall -pthread
gcc -o mutex-nostarve mutex-nostarve.c -Wall -pthread
```

원본 파일은 skeleton이라 그대로는 완성 프로그램이 아니다. 아래 `정답/해설` toggle의 코드를 채워 넣어 테스트하면 된다.

## Source Code

### `fork-join.c`

```c
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include "common_threads.h"

sem_t s; 

void *child(void *arg) {
    printf("child\n");
    // use semaphore here
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p;
    printf("parent: begin\n");
    // init semaphore here
    Pthread_create(&p, NULL, child, NULL);
    // use semaphore here
    printf("parent: end\n");
    return 0;
}
```

### `rendezvous.c`

```c
#include <stdio.h>
#include <unistd.h>
#include "common_threads.h"

// If done correctly, each child should print their "before" message
// before either prints their "after" message. Test by adding sleep(1)
// calls in various locations.

sem_t s1, s2;

void *child_1(void *arg) {
    printf("child 1: before\n");
    // what goes here?
    printf("child 1: after\n");
    return NULL;
}

void *child_2(void *arg) {
    printf("child 2: before\n");
    // what goes here?
    printf("child 2: after\n");
    return NULL;
}

int main(int argc, char *argv[]) {
    pthread_t p1, p2;
    printf("parent: begin\n");
    // init semaphores here
    Pthread_create(&p1, NULL, child_1, NULL);
    Pthread_create(&p2, NULL, child_2, NULL);
    Pthread_join(p1, NULL);
    Pthread_join(p2, NULL);
    printf("parent: end\n");
    return 0;
}
```

### `barrier.c`

```c
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "common_threads.h"

// If done correctly, each child should print their "before" message
// before either prints their "after" message. Test by adding sleep(1)
// calls in various locations.

// You likely need two semaphores to do this correctly, and some
// other integers to track things.

typedef struct __barrier_t {
    // add semaphores and other information here
} barrier_t;

barrier_t b;

void barrier_init(barrier_t *b, int num_threads) {
    // initialization code goes here
}

void barrier(barrier_t *b) {
    // barrier code goes here
}
```

### `reader-writer.c` / `reader-writer-nostarve.c`

두 파일의 skeleton은 동일하다. `reader-writer.c`는 reader-preference 방식으로 먼저 풀고, `reader-writer-nostarve.c`는 writer가 기다리기 시작하면 새 reader가 앞지르지 못하게 만들어야 한다.

```c
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "common_threads.h"

typedef struct __rwlock_t {
} rwlock_t;

void rwlock_init(rwlock_t *rw) {
}

void rwlock_acquire_readlock(rwlock_t *rw) {
}

void rwlock_release_readlock(rwlock_t *rw) {
}

void rwlock_acquire_writelock(rwlock_t *rw) {
}

void rwlock_release_writelock(rwlock_t *rw) {
}
```

### `mutex-nostarve.c`

```c
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include "common_threads.h"

//
// Here, you have to write (almost) ALL the code. Oh no!
// How can you show that a thread does not starve
// when attempting to acquire this mutex you build?
//

typedef __ns_mutex_t {
} ns_mutex_t;

void ns_mutex_init(ns_mutex_t *m) {
}

void ns_mutex_acquire(ns_mutex_t *m) {
}

void ns_mutex_release(ns_mutex_t *m) {
}

void *worker(void *arg) {
    return NULL;
}

int main(int argc, char *argv[]) {
    printf("parent: begin\n");
    printf("parent: end\n");
    return 0;
}
```

주의: 원본 `mutex-nostarve.c`의 `typedef __ns_mutex_t`는 그대로는 C 문법상 불완전하다. 실제 구현할 때는 `typedef struct __ns_mutex_t { ... } ns_mutex_t;` 형태로 고쳐야 한다.

## 문제 1

첫 번째 문제는 본문에서 설명한 fork/join 문제의 해법을 구현하고 테스트하는 것이다. 해법이 본문에 나와 있더라도 직접 타이핑해 보는 것이 중요하다. `fork-join.c`를 참고하라. child 쪽에 `sleep(1)`을 추가해서 parent가 정말 child를 기다리는지 확인하라.

<details>
<summary>정답/해설</summary>
	초기값 `0`인 semaphore를 사용한다. child가 끝나기 전에는 parent의 `Sem_wait()`가 통과하지 못하고, child가 `Sem_post()`를 호출하면 parent가 진행한다.
	
	```c
	sem_t s;
	
	void *child(void *arg) {
	    sleep(1);
	    printf("child\n");
	    Sem_post(&s);
	    return NULL;
	}
	
	int main(int argc, char *argv[]) {
	    pthread_t p;
	    printf("parent: begin\n");
	    Sem_init(&s, 0);
	    Pthread_create(&p, NULL, child, NULL);
	    Sem_wait(&s);
	    printf("parent: end\n");
	    return 0;
	}
	```
	
	예상 출력 순서는 항상 `parent: begin -> child -> parent: end`이다.
</details>

## 문제 2

rendezvous 문제를 일반화해서 보자. 두 thread가 있고, 둘 다 rendezvous point에 들어가려 한다. 어느 thread도 다른 thread가 해당 지점에 들어오기 전에 그 지점을 빠져나가면 안 된다. 이 작업에 semaphore 두 개를 사용해 보라. `rendezvous.c`를 참고하라.

<details>
<summary>정답/해설</summary>
	각 thread가 자기 도착을 알리는 semaphore 하나씩을 둔다. 둘 다 `before`를 출력한 뒤 자기 semaphore를 `post`하고, 상대 semaphore를 `wait`한다.
	
	```c
	sem_t s1, s2;
	
	void *child_1(void *arg) {
	    printf("child 1: before\n");
	    Sem_post(&s1);
	    Sem_wait(&s2);
	    printf("child 1: after\n");
	    return NULL;
	}
	
	void *child_2(void *arg) {
	    printf("child 2: before\n");
	    Sem_post(&s2);
	    Sem_wait(&s1);
	    printf("child 2: after\n");
	    return NULL;
	}
	
	int main(int argc, char *argv[]) {
	    pthread_t p1, p2;
	    printf("parent: begin\n");
	    Sem_init(&s1, 0);
	    Sem_init(&s2, 0);
	    Pthread_create(&p1, NULL, child_1, NULL);
	    Pthread_create(&p2, NULL, child_2, NULL);
	    Pthread_join(p1, NULL);
	    Pthread_join(p2, NULL);
	    printf("parent: end\n");
	    return 0;
	}
	```
	
	`after`가 하나라도 출력되려면 두 thread의 `before`가 모두 먼저 출력되어야 한다.
</details>

## 문제 3

barrier synchronization의 일반 해법을 구현하라. 순차 코드의 두 지점 `P1`, `P2`가 있다고 하자. `P1`과 `P2` 사이에 barrier를 두면 모든 thread가 `P1`을 실행하기 전에는 어떤 thread도 `P2`를 실행하지 못한다. 실행 중인 총 thread 수 `N`을 알고 있고, 모든 thread가 barrier에 들어온다고 가정한다. `barrier.c`를 참고하라.

<details>
<summary>정답/해설</summary>
	재사용 가능한 barrier는 `mutex`, `turnstile1`, `turnstile2`, `count`, `num_threads`로 구현할 수 있다. 첫 번째 turnstile은 모든 thread가 도착할 때까지 막고, 두 번째 turnstile은 barrier가 다음 라운드에서 다시 쓰일 수 있게 reset을 보장한다.
	
	```c
	typedef struct __barrier_t {
	    int num_threads;
	    int count;
	    sem_t mutex;
	    sem_t turnstile1;
	    sem_t turnstile2;
	} barrier_t;
	
	void barrier_init(barrier_t *b, int num_threads) {
	    b->num_threads = num_threads;
	    b->count = 0;
	    Sem_init(&b->mutex, 1);
	    Sem_init(&b->turnstile1, 0);
	    Sem_init(&b->turnstile2, 1);
	}
	
	void barrier(barrier_t *b) {
	    Sem_wait(&b->mutex);
	    b->count++;
	    if (b->count == b->num_threads) {
	        Sem_wait(&b->turnstile2);
	        Sem_post(&b->turnstile1);
	    }
	    Sem_post(&b->mutex);
	
	    Sem_wait(&b->turnstile1);
	    Sem_post(&b->turnstile1);
	
	    Sem_wait(&b->mutex);
	    b->count--;
	    if (b->count == 0) {
	        Sem_wait(&b->turnstile1);
	        Sem_post(&b->turnstile2);
	    }
	    Sem_post(&b->mutex);
	
	    Sem_wait(&b->turnstile2);
	    Sem_post(&b->turnstile2);
	}
	```
	
	한 번만 쓰는 barrier라면 더 단순화할 수 있지만, 이 해법은 barrier가 반복 호출되어도 안전하다.
</details>

## 문제 4

본문에서 설명한 reader-writer 문제를 풀어라. 첫 번째 시도에서는 starvation은 걱정하지 않아도 된다. `reader-writer.c`를 참고하라. `sleep()`을 추가해서 기대한 대로 동작하는지 보여라. starvation 문제가 존재함을 보일 수 있는가?

<details>
<summary>정답/해설</summary>
	기본 해법은 reader-preference reader-writer lock이다. 첫 reader가 writer lock을 잡고, 마지막 reader가 writer lock을 놓는다. 여러 reader는 동시에 들어갈 수 있지만 writer는 단독으로만 들어간다.
	
	```c
	typedef struct __rwlock_t {
	    sem_t lock;
	    sem_t writelock;
	    int readers;
	} rwlock_t;
	
	void rwlock_init(rwlock_t *rw) {
	    rw->readers = 0;
	    Sem_init(&rw->lock, 1);
	    Sem_init(&rw->writelock, 1);
	}
	
	void rwlock_acquire_readlock(rwlock_t *rw) {
	    Sem_wait(&rw->lock);
	    rw->readers++;
	    if (rw->readers == 1)
	        Sem_wait(&rw->writelock);
	    Sem_post(&rw->lock);
	}
	
	void rwlock_release_readlock(rwlock_t *rw) {
	    Sem_wait(&rw->lock);
	    rw->readers--;
	    if (rw->readers == 0)
	        Sem_post(&rw->writelock);
	    Sem_post(&rw->lock);
	}
	
	void rwlock_acquire_writelock(rwlock_t *rw) {
	    Sem_wait(&rw->writelock);
	}
	
	void rwlock_release_writelock(rwlock_t *rw) {
	    Sem_post(&rw->writelock);
	}
	```
	
	starvation은 writer가 기다리는 동안 reader가 계속 새로 들어오는 경우에 생긴다. reader가 하나라도 남아 있으면 `writelock`이 풀리지 않고, 이 구현은 새 reader가 대기 중인 writer를 앞지르는 것을 막지 않는다.
</details>

## 문제 5

reader-writer 문제를 다시 보되, 이번에는 starvation을 고려하라. 모든 reader와 writer가 결국 progress하도록 어떻게 보장할 수 있는가? `reader-writer-nostarve.c`를 참고하라.

<details>
<summary>정답/해설</summary>
	`turnstile` semaphore를 추가해 공정성을 보강한다. writer가 `turnstile`에서 기다리기 시작하면 새 reader는 그 writer를 앞지를 수 없다. 이미 들어간 reader들은 끝까지 진행하고, 그 다음 writer가 들어간다.
	
	```c
	typedef struct __rwlock_t {
	    sem_t lock;
	    sem_t writelock;
	    sem_t turnstile;
	    int readers;
	} rwlock_t;
	
	void rwlock_init(rwlock_t *rw) {
	    rw->readers = 0;
	    Sem_init(&rw->lock, 1);
	    Sem_init(&rw->writelock, 1);
	    Sem_init(&rw->turnstile, 1);
	}
	
	void rwlock_acquire_readlock(rwlock_t *rw) {
	    Sem_wait(&rw->turnstile);
	    Sem_post(&rw->turnstile);
	
	    Sem_wait(&rw->lock);
	    rw->readers++;
	    if (rw->readers == 1)
	        Sem_wait(&rw->writelock);
	    Sem_post(&rw->lock);
	}
	
	void rwlock_release_readlock(rwlock_t *rw) {
	    Sem_wait(&rw->lock);
	    rw->readers--;
	    if (rw->readers == 0)
	        Sem_post(&rw->writelock);
	    Sem_post(&rw->lock);
	}
	
	void rwlock_acquire_writelock(rwlock_t *rw) {
	    Sem_wait(&rw->turnstile);
	    Sem_wait(&rw->writelock);
	}
	
	void rwlock_release_writelock(rwlock_t *rw) {
	    Sem_post(&rw->writelock);
	    Sem_post(&rw->turnstile);
	}
	```
	
	이 방식은 reader를 완전히 직렬화하지는 않는다. writer가 없으면 reader들은 빠르게 turnstile을 통과한 뒤 기존 reader-preference 방식처럼 동시에 읽을 수 있다. writer가 대기하면 새 reader는 turnstile에서 막히므로 writer starvation이 완화된다.
</details>

## 문제 6

semaphore를 이용해 no-starve mutex를 만들어라. 이 mutex에서는 acquire를 시도한 thread가 결국 mutex를 획득해야 한다. `mutex-nostarve.c`를 참고하라.

<details>
<summary>정답/해설</summary>
	고전적인 해법은 two-room no-starve mutex이다. thread는 먼저 `room1`에 들어가고, `turnstile1`을 통과하면 `room2`로 이동한다. `room1`에 남은 thread가 없을 때만 `turnstile2`를 열어 `room2`에 있는 thread들을 순서대로 critical section으로 보낸다. 이렇게 하면 새로 들어오는 thread가 이미 기다리던 thread를 계속 앞지르지 못한다.
	
	```c
	typedef struct __ns_mutex_t {
	    sem_t mutex;
	    sem_t turnstile1;
	    sem_t turnstile2;
	    int room1;
	    int room2;
	} ns_mutex_t;
	
	void ns_mutex_init(ns_mutex_t *m) {
	    m->room1 = 0;
	    m->room2 = 0;
	    Sem_init(&m->mutex, 1);
	    Sem_init(&m->turnstile1, 1);
	    Sem_init(&m->turnstile2, 0);
	}
	
	void ns_mutex_acquire(ns_mutex_t *m) {
	    Sem_wait(&m->mutex);
	    m->room1++;
	    Sem_post(&m->mutex);
	
	    Sem_wait(&m->turnstile1);
	    m->room2++;
	
	    Sem_wait(&m->mutex);
	    m->room1--;
	    if (m->room1 == 0) {
	        Sem_post(&m->mutex);
	        Sem_post(&m->turnstile2);
	    } else {
	        Sem_post(&m->mutex);
	        Sem_post(&m->turnstile1);
	    }
	
	    Sem_wait(&m->turnstile2);
	    m->room2--;
	}
	
	void ns_mutex_release(ns_mutex_t *m) {
	    if (m->room2 == 0)
	        Sem_post(&m->turnstile1);
	    else
	        Sem_post(&m->turnstile2);
	}
	```
	
	테스트는 여러 worker thread가 같은 counter를 반복 증가시키게 만들고, 각 thread가 critical section에 들어간 횟수를 기록하면 된다. no-starve가 없다면 일부 thread가 계속 밀릴 수 있지만, 이 구조에서는 이미 `room1/room2`에 들어온 thread batch가 새로 도착한 thread에게 무한히 추월당하지 않는다.
</details>

## 문제 7

이런 문제들이 재미있다면 Downey의 무료 책 *The Little Book of Semaphores*를 더 읽어 보라. 비슷한 semaphore 문제가 많이 들어 있다.

<details>
<summary>정답/해설</summary>
	이 문항은 추가 코딩 문제가 아니라 참고 자료 안내다. 이 장의 HW가 다루는 핵심 패턴은 다음과 같다.
	
	- signaling: `fork-join`
	- rendezvous: 서로가 특정 지점에 도착할 때까지 대기
	- barrier: N개 thread가 모두 도착할 때까지 대기
	- lightswitch: 첫 reader가 lock을 잡고 마지막 reader가 lock을 놓는 패턴
	- turnstile: starvation을 줄이기 위해 새 진입자를 잠시 막는 패턴
	- no-starve mutex: 이미 대기 중인 thread가 무한히 추월당하지 않게 하는 패턴
</details>

## 핵심 요약

- semaphore 초기값 `0`은 event/signaling에, `1`은 mutex에 자주 쓰인다.
- fork/join은 child가 `post`, parent가 `wait`하는 단방향 signaling이다.
- rendezvous는 양방향 signaling이다.
- barrier는 count를 보호하는 mutex와 통과를 제어하는 turnstile이 필요하다.
- reader-writer lock은 쉽게 만들 수 있지만 reader-preference 방식은 writer starvation을 만들 수 있다.
- starvation-free 해법에는 새로 들어오는 thread가 이미 기다리는 thread를 계속 앞지르지 못하게 하는 gate/turnstile이 필요하다.
