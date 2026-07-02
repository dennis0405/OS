# 16강 HW - Common Concurrency Problems (`threads-bugs`)

출처: OSTEP Chapter 32, *Common Concurrency Problems* 하단 Homework.

이 과제는 단순화된 `vector_add()` 루틴에서 deadlock이 어떻게 생기고, lock ordering, try-lock, hold-and-wait 회피, atomic fetch-and-add 같은 방식이 각각 어떤 trade-off를 갖는지 관찰하는 것이다. 핵심은 deadlock의 4가지 조건 중 어떤 조건을 깨는지와, deadlock을 피하더라도 성능/의미론이 어떻게 달라지는지를 보는 것이다.

## 파일

- `Makefile`: 5개 실행 파일 빌드 규칙
- `README.md`: 과제 설명과 flag 설명
- `common.h`, `common_threads.h`: helper macro와 timing helper
- `main-header.h`: 전역 option 변수
- `main-common.c`: argument parsing, thread 생성, worker loop
- `vector-header.h`: `vector_t` 구조체와 `VECTOR_SIZE`
- `vector-deadlock.c`: `dst` lock 후 `src` lock을 잡는 deadlock 가능 버전
- `vector-global-order.c`: vector 주소의 전역 순서대로 lock을 잡는 버전
- `vector-try-wait.c`: `pthread_mutex_trylock()` 실패 시 잡은 lock을 놓고 재시도하는 버전
- `vector-avoid-hold-and-wait.c`: lock 획득 구간을 global lock으로 감싸 hold-and-wait을 피하는 버전
- `vector-nolock.c`: mutex 없이 atomic fetch-and-add를 쓰는 버전

## 실행 예시

```bash
cd 16/HW/threads-bugs
make
./vector-deadlock -n 2 -l 1 -v
./vector-deadlock -n 2 -l 1000 -d
./vector-global-order -t -n 2 -l 100000 -d
./vector-try-wait -t -n 4 -l 100000 -d
./vector-avoid-hold-and-wait -t -n 4 -l 100000 -d -p
./vector-nolock -t -n 4 -l 100000 -d -p
```

자주 쓰는 flag:

- `-d`: deadlock이 생길 수 있도록 홀수 thread가 vector 인자 순서를 반대로 호출한다.
- `-p`: thread마다 별도 vector pair를 사용해 병렬성을 높인다.
- `-n`: thread 수
- `-l`: 각 thread의 `vector_add()` 반복 횟수
- `-v`: verbose 출력
- `-t`: 실행 시간 출력

아래 성능 수치는 이 머신에서 측정한 대표값이다. thread scheduling과 CPU 상태에 따라 약간 달라질 수 있다.

## Source Code

### `vector-header.h`

```c
#define VECTOR_SIZE (100)

typedef struct __vector {
    pthread_mutex_t lock;
    int values[VECTOR_SIZE];
} vector_t;
```

### `main-common.c` 핵심 흐름

```c
void *worker(void *arg) {
    thread_arg_t *args = (thread_arg_t *) arg;
    int i, v0, v1;
    for (i = 0; i < loops; i++) {
        if (args->vector_add_order == 0) {
            v0 = args->vector_0;
            v1 = args->vector_1;
        } else {
            v0 = args->vector_1;
            v1 = args->vector_0;
        }

        print_info(0, args->tid, v0, v1);
        vector_add(&v[v0], &v[v1]);
        print_info(1, args->tid, v0, v1);
    }
    return NULL;
}
```

`-d`가 켜지고 thread id가 홀수이면 `vector_add(v1, v0)`처럼 인자 순서를 뒤집는다. `-p`가 꺼져 있으면 모든 thread가 `v[0]`, `v[1]`을 공유하고, `-p`가 켜져 있으면 thread마다 `v[2*i]`, `v[2*i+1]`을 사용한다.

### `vector-deadlock.c`

```c
void vector_add(vector_t *v_dst, vector_t *v_src) {
    Pthread_mutex_lock(&v_dst->lock);
    Pthread_mutex_lock(&v_src->lock);
    int i;
    for (i = 0; i < VECTOR_SIZE; i++) {
        v_dst->values[i] = v_dst->values[i] + v_src->values[i];
    }
    Pthread_mutex_unlock(&v_dst->lock);
    Pthread_mutex_unlock(&v_src->lock);
}
```

### `vector-global-order.c`

```c
void vector_add(vector_t *v_dst, vector_t *v_src) {
    if (v_dst < v_src) {
        Pthread_mutex_lock(&v_dst->lock);
        Pthread_mutex_lock(&v_src->lock);
    } else if (v_dst > v_src) {
        Pthread_mutex_lock(&v_src->lock);
        Pthread_mutex_lock(&v_dst->lock);
    } else {
        Pthread_mutex_lock(&v_src->lock);
    }
    int i;
    for (i = 0; i < VECTOR_SIZE; i++) {
        v_dst->values[i] = v_dst->values[i] + v_src->values[i];
    }
    Pthread_mutex_unlock(&v_src->lock);
    if (v_dst != v_src)
        Pthread_mutex_unlock(&v_dst->lock);
}
```

### `vector-try-wait.c`

```c
int retry = 0;

void vector_add(vector_t *v_dst, vector_t *v_src) {
  top:
    if (pthread_mutex_trylock(&v_dst->lock) != 0) {
        goto top;
    }
    if (pthread_mutex_trylock(&v_src->lock) != 0) {
        retry++;
        Pthread_mutex_unlock(&v_dst->lock);
        goto top;
    }
    int i;
    for (i = 0; i < VECTOR_SIZE; i++) {
        v_dst->values[i] = v_dst->values[i] + v_src->values[i];
    }
    Pthread_mutex_unlock(&v_dst->lock);
    Pthread_mutex_unlock(&v_src->lock);
}

void fini() {
    printf("Retries: %d\n", retry);
}
```

### `vector-avoid-hold-and-wait.c`

```c
pthread_mutex_t global = PTHREAD_MUTEX_INITIALIZER;

void vector_add(vector_t *v_dst, vector_t *v_src) {
    Pthread_mutex_lock(&global);
    Pthread_mutex_lock(&v_dst->lock);
    Pthread_mutex_lock(&v_src->lock);
    Pthread_mutex_unlock(&global);
    int i;
    for (i = 0; i < VECTOR_SIZE; i++) {
        v_dst->values[i] = v_dst->values[i] + v_src->values[i];
    }
    Pthread_mutex_unlock(&v_dst->lock);
    Pthread_mutex_unlock(&v_src->lock);
}
```

### `vector-nolock.c`

```c
int fetch_and_add(int * variable, int value) {
    asm volatile("lock; xaddl %%eax, %2;"
                 :"=a" (value)
                 :"a" (value), "m" (*variable)
                 :"memory");
    return value;
}

void vector_add(vector_t *v_dst, vector_t *v_src) {
    int i;
    for (i = 0; i < VECTOR_SIZE; i++) {
        fetch_and_add(&v_dst->values[i], v_src->values[i]);
    }
}
```

## 문제 1

먼저 프로그램이 전반적으로 어떻게 동작하는지, 중요한 option들이 무엇인지 이해하라. `vector-deadlock.c`, `main-common.c`, 관련 파일을 읽어라. 그 다음 `./vector-deadlock -n 2 -l 1 -v`를 실행하라. thread 2개를 만들고, 각 thread가 vector add를 한 번 수행하며, verbose mode로 출력한다. 출력이 무엇을 의미하는지 설명하라. 실행할 때마다 출력은 어떻게 달라지는가?

<details>
<summary>정답/해설</summary>
	`-d`가 없으므로 두 thread 모두 `vector_add(v[0], v[1])`를 호출한다. 둘 다 lock을 `v[0] -> v[1]` 순서로 잡기 때문에 circular wait이 생기지 않는다.
	
	이 환경에서 3번 실행한 출력은 모두 아래처럼 나왔다.
	
	```text
	->add(0, 1)
	<-add(0, 1)
	              ->add(0, 1)
	              <-add(0, 1)
	```
	
	`->add`는 `vector_add()` 진입, `<-add`는 반환을 뜻한다. indentation은 thread id를 시각적으로 구분하기 위한 것이다. run-to-run 출력 순서는 scheduler에 따라 바뀔 수 있지만, 이 조건에서는 둘 다 같은 lock 순서를 사용하므로 deadlock은 나지 않는다. 이 머신에서는 thread 0이 먼저 끝난 뒤 thread 1이 실행되는 출력이 안정적으로 관찰됐다.
</details>

## 문제 2

이제 `-d` flag를 추가하고, loop 횟수 `-l`을 1에서 더 큰 값으로 바꿔 보라. 무슨 일이 일어나는가? 코드는 항상 deadlock되는가?

<details>
<summary>정답/해설</summary>
	`-d`를 켜면 홀수 thread가 인자 순서를 뒤집는다. thread 0은 `vector_add(v[0], v[1])`, thread 1은 `vector_add(v[1], v[0])`를 호출한다. 따라서 한 thread가 `v[0]`을 잡고 `v[1]`을 기다리고, 다른 thread가 `v[1]`을 잡고 `v[0]`을 기다리면 deadlock이 된다.
	
	`timeout 1s` 기준 관찰 결과:
	
	```text
	./vector-deadlock -n 2 -d
	
	loops=1       done done done done done
	loops=2       done done done done done
	loops=10      done done done done done
	loops=100     done done timeout done done
	loops=1000    timeout timeout timeout timeout timeout
	loops=10000   timeout timeout timeout timeout timeout
	loops=100000  timeout timeout timeout timeout timeout
	```
	
	항상 deadlock되는 것은 아니다. deadlock은 특정 interleaving이 필요하다. loop 수가 작으면 운 좋게 끝날 수 있고, loop 수가 커질수록 위험한 interleaving을 만날 확률이 높아진다.
</details>

## 문제 3

thread 수 `-n`을 바꾸면 결과가 어떻게 달라지는가? deadlock이 절대 발생하지 않도록 보장하는 `-n` 값이 있는가?

<details>
<summary>정답/해설</summary>
	`-d -l 1000`에서 관찰한 결과:
	
	```text
	n=1   done done done
	n=2   timeout timeout timeout
	n=3   timeout timeout timeout
	n=4   timeout timeout timeout
	n=5   timeout timeout timeout
	n=8   timeout timeout timeout
	n=16  timeout timeout timeout
	```
	
	`n=1`은 다른 thread와 lock 순서가 충돌할 수 없으므로 deadlock이 구조적으로 불가능하다. `n>=2`에서는 `-d` 때문에 서로 반대 순서로 같은 두 vector lock을 잡는 thread가 생길 수 있으므로 deadlock 가능성이 있다.
</details>

## 문제 4

이제 `vector-global-order.c`를 살펴보라. 코드가 무엇을 하려는지 이해하라. 왜 이 코드가 deadlock을 피하는가? 또한 `vector_add()`에서 source와 destination vector가 같은 경우를 왜 특별 처리하는가?

<details>
<summary>정답/해설</summary>
	`vector-global-order.c`는 vector 객체의 주소를 기준으로 전체 lock 순서를 정한다. 모든 thread가 더 낮은 주소의 vector lock을 먼저 잡고, 더 높은 주소의 lock을 나중에 잡는다. 그러면 thread마다 `vector_add()` 인자 순서가 달라도 실제 lock 획득 순서는 하나로 통일된다.
	
	deadlock의 circular wait 조건이 깨지므로 deadlock이 방지된다.
	
	`v_dst == v_src` 특별 처리는 같은 mutex를 두 번 lock하지 않기 위해 필요하다. POSIX 기본 mutex는 재귀 mutex가 아니므로 같은 thread가 같은 lock을 다시 잡으려 하면 자기 자신을 기다리며 멈출 수 있다. 따라서 source와 destination이 같은 경우에는 lock을 한 번만 잡고 한 번만 풀어야 한다.
</details>

## 문제 5

`./vector-global-order -t -n 2 -l 100000 -d`를 실행하라. 완료까지 얼마나 걸리는가? loop 수나 thread 수를 늘리면 전체 시간은 어떻게 바뀌는가?

<details>
<summary>정답/해설</summary>
	이 환경에서는 `-t -n 2 -l 100000 -d`가 대략 `0.02-0.03`초에 완료됐다. global ordering은 deadlock을 피하므로 `-d`를 켜도 멈추지 않는다.
	
	loop 수 변화, `n=2`, 3회 평균:
	
	```text
	loops=100000   avg 0.030s
	loops=500000   avg 0.117s
	loops=1000000  avg 0.207s
	```
	
	thread 수 변화, `loops=100000`:
	
	```text
	n=2  0.02s
	n=4  0.11s
	n=8  0.34s
	```
	
	`-p` 없이 모든 thread가 같은 두 vector를 사용하면 lock contention이 커진다. loop 수가 늘면 작업량이 늘고, thread 수가 늘면 같은 lock을 두고 경쟁하는 thread가 늘어 시간이 증가한다.
</details>

## 문제 6

parallelism flag `-p`를 켜면 어떻게 되는가? 각 thread가 서로 다른 vector를 add하는 경우(`-p`)와 같은 vector를 add하는 경우에 성능이 얼마나 달라질 것으로 예상하는가?

<details>
<summary>정답/해설</summary>
	`-p`를 켜면 thread마다 별도 vector pair를 사용한다. 즉, `n`개의 thread가 같은 `v[0]`, `v[1]` lock을 놓고 경쟁하지 않는다.
	
	`vector-global-order`, `loops=100000`, `-d` 기준:
	
	```text
	mode        n=2    n=4    n=8
	same vec    0.02   0.11   0.34
	-p          0.01   0.02   0.03
	```
	
	예상대로 `-p`가 훨씬 빠르다. global ordering 자체는 deadlock 방지에는 좋지만, 같은 vector를 공유하면 결국 같은 lock에서 serialize된다. 반대로 `-p`에서는 lock 대상이 분리되어 병렬성이 살아난다.
</details>

## 문제 7

`vector-try-wait.c`를 보라. 먼저 코드를 이해하라. 첫 번째 `pthread_mutex_trylock()` 호출이 정말 필요한가? 코드를 실행하라. global order 방식과 비교해 얼마나 빠른가? thread 수가 증가하면 코드가 세는 retry 횟수는 어떻게 변하는가?

<details>
<summary>정답/해설</summary>
	첫 번째 `pthread_mutex_trylock()`은 deadlock 회피 관점에서는 꼭 필요하지 않다. 첫 번째 lock을 잡을 때는 아직 다른 lock을 들고 있지 않으므로 blocking `pthread_mutex_lock()`을 써도 hold-and-wait을 만들지 않는다. 핵심은 두 번째 lock 획득에 실패했을 때 첫 번째 lock을 놓고 재시도하는 것이다.
	
	다만 현재 구현은 `v_dst == v_src`인 경우 같은 mutex에 두 번째 trylock을 시도하므로 계속 실패하고 재시도할 수 있다. 이 과제의 main workload는 같은 vector를 source/destination으로 넘기지 않지만, 일반 구현이라면 특별 처리가 필요하다.
	
	`loops=100000`, `-d` 기준:
	
	```text
	mode       n=2       n=4        n=8
	same vec   0.06s     0.52s      2.42s
	retries    634971    2325207    7939430
	
	-p         0.01s     0.02s      0.03s
	retries    0         0          0
	```
	
	같은 vector를 공유하면 retry가 폭증해서 global order보다 느려진다. `-p`에서는 thread들이 서로 다른 vector를 쓰므로 lock 충돌이 거의 없어 retry가 0이고 성능도 좋아진다.
</details>

## 문제 8

`vector-avoid-hold-and-wait.c`를 보라. 이 접근법의 주요 문제는 무엇인가? `-p`를 켰을 때와 끄고 실행했을 때, 다른 버전들과 성능을 비교하라.

<details>
<summary>정답/해설</summary>
	이 접근법은 lock 획득 구간 전체를 하나의 global lock으로 감싼다. 덕분에 한 thread가 vector lock 하나를 들고 다른 vector lock을 기다리는 hold-and-wait pattern이 생기지 않는다. 하지만 모든 thread가 lock 획득 단계에서 global lock을 통과해야 하므로 scalability가 떨어진다.
	
	`loops=100000`, `-d` 기준:
	
	```text
	program                    mode       n=2    n=4    n=8
	vector-global-order         same       0.02   0.11   0.34
	vector-global-order         -p         0.01   0.02   0.03
	vector-try-wait             same       0.06   0.52   2.42
	vector-try-wait             -p         0.01   0.02   0.03
	vector-avoid-hold-and-wait  same       0.05   0.18   0.37
	vector-avoid-hold-and-wait  -p         0.03   0.08   0.23
	```
	
	`-p`에서도 `vector-avoid-hold-and-wait`가 global order보다 확장성이 좋지 않다. 실제 vector들은 독립적이어도 lock 획득을 위해 global lock을 지나야 하기 때문이다.
</details>

## 문제 9

마지막으로 `vector-nolock.c`를 보라. 이 버전은 lock을 전혀 사용하지 않는다. 다른 버전과 정확히 같은 semantics를 제공하는가? 왜 그런가?

<details>
<summary>정답/해설</summary>
	정확히 같은 semantics를 제공하지 않는다. lock을 쓰는 버전들은 `vector_add()` 전체가 하나의 critical section처럼 동작한다. 즉, vector의 100개 element 업데이트가 다른 `vector_add()`와 섞이지 않는다.
	
	`vector-nolock.c`는 각 element마다 atomic fetch-and-add를 수행한다. 따라서 각 element 업데이트 자체는 atomic이지만, 전체 vector update는 atomic하지 않다. 다른 thread가 중간 상태를 보거나, source vector 값이 element별로 다른 시점의 값일 수 있다.
	
	결론적으로 data race는 줄일 수 있지만, "전체 vector add가 한 번에 일어난다"는 의미론은 보장하지 않는다.
</details>

## 문제 10

`vector-nolock.c`의 성능을 다른 버전과 비교하라. thread들이 같은 두 vector를 작업할 때와(`-p` 없음), 각자 별도 vector를 작업할 때(`-p`) 각각 어떻게 동작하는가?

<details>
<summary>정답/해설</summary>
	`loops=100000`, `-d` 기준:
	
	```text
	program                    mode       n=2    n=4    n=8
	vector-global-order         same       0.02   0.11   0.34
	vector-global-order         -p         0.01   0.02   0.03
	vector-avoid-hold-and-wait  same       0.05   0.18   0.37
	vector-avoid-hold-and-wait  -p         0.03   0.08   0.23
	vector-nolock               same       0.21   0.60   1.16
	vector-nolock               -p         0.06   0.08   0.13
	```
	
	이 환경에서는 no-lock 버전이 항상 가장 빠르지는 않았다. `lock; xaddl` 같은 atomic instruction은 비용이 크고, 같은 cache line/같은 vector element에 여러 thread가 접근하면 cache coherence 비용도 커진다.
	
	`-p`를 켜면 contention이 줄어 no-lock도 빨라지지만, global order의 `-p` 결과보다 빠르지는 않았다. no-lock 버전은 deadlock 걱정은 없지만, 성능 이점이 workload와 hardware에 의존하고, 문제 9의 의미론 차이도 감수해야 한다.
</details>

## 핵심 요약

- `vector-deadlock.c`는 `dst -> src` 순서로 lock을 잡기 때문에 반대 순서 호출이 섞이면 deadlock될 수 있다.
- deadlock은 항상 발생하는 deterministic bug가 아니라 scheduling-dependent bug다.
- global lock ordering은 circular wait을 깨는 가장 깔끔한 deadlock avoidance 방식이다.
- try-lock 방식은 deadlock은 피하지만 contention이 심하면 retry가 폭증한다.
- hold-and-wait 회피 방식은 단순하지만 global acquisition lock 때문에 병렬성이 줄어든다.
- no-lock atomic 방식은 deadlock을 없애지만, 전체 `vector_add()`의 atomicity를 보장하지 않는다.
- deadlock avoidance는 correctness만의 문제가 아니라 성능과 semantics의 trade-off까지 함께 봐야 한다.
