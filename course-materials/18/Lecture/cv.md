### Condition Variables & Mutexes — Yet Another Sync Construct {toggle="true"}
	#### Monitor 없이도 CV는 쓸 수 있음 {toggle="true"}
		- Monitor는 **언어 차원의 추상화** — 컴파일러가 mutex와 procedure entry/exit를 자동으로 끼워 넣어 줌.
		- 반면 C/POSIX에는 monitor 키워드가 없음. 대신 **mutex + condition variable**을 명시적으로 조합해서 같은 효과를 냄.
		- monitor에서는 entry/exit 시점이 procedure 단위로 고정되지만, CV+mutex 조합에서는 임의 지점에서 더 세밀하게(`finer granularity`) lock을 잡고 풀 수 있음.
		- 각 CV는 **독립적인 조건**에 대해 wait/signal을 할 수 있으므로 여러 조건을 분리해서 다룰 수 있음 (e.g. `not_full`, `not_empty`).
	#### Condition Variable의 본질 {toggle="true"}
		- CV는 **사건(event)을 기다리는 명시적 큐**. 자신의 조건이 아직 만족되지 않으면 thread가 그 큐에 자신을 등록하고 잠.
		- 반드시 **mutex와 함께** 사용해야 함 — CV 자체는 race condition을 막아주지 않음.
		- CV와 관련된 조건 변수(공유 상태)를 다루는 모든 코드는 **mutex가 보호하는 critical section 안**에서 실행되어야 함.

### CV의 핵심 연산: wait / signal / broadcast {toggle="true"}
	#### `wait(cond_t *cv, mutex_t *mutex)` {toggle="true"}
		- 호출 시점에 mutex가 **이미 잡혀 있다고 가정**.
		- 동작:
			- caller를 **잠재우고**(sleep) **atomic하게** mutex를 release.
			- 깨어날 때 다시 mutex를 acquire한 후 return.
		- 이 "release + sleep"의 원자성이 핵심 — 둘 사이에 다른 thread가 끼어들어 signal을 놓치는 일이 없도록 함.
	#### `signal(cond_t *cv)` {toggle="true"}
		- CV의 wait queue에 있는 **단 하나의** thread를 깨움.
		- semaphore의 `V`와 결정적 차이: **대기자가 없으면 signal은 사라짐** (lost). semaphore는 카운터에 누적되지만 CV는 history가 없음.
		- **Mesa semantics**: signaler는 signal 후에도 그대로 실행을 계속함. 깨어난 waiter는 ready 상태가 될 뿐 즉시 실행되는 것이 아님.
	#### `broadcast(cond_t *cv)` {toggle="true"}
		- wait queue에 있는 **모든** thread를 깨움.
		- 대기자가 없으면 아무 일도 안 하고 return.
		- 어떤 thread를 깨워야 할지 signaler가 알 수 없을 때 사용 → 뒤에 나오는 *covering condition* 패턴의 핵심.

### Pthreads Interface {toggle="true"}
	#### 자료형과 초기화 {toggle="true"}
		- `pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;`
		- `pthread_cond_t  c = PTHREAD_COND_INITIALIZER;`
	#### 표준 wait/signal 패턴 {toggle="true"}
		- wait side:
			- `pthread_mutex_lock(&m);`
			- `pthread_cond_wait(&c, &m);` — lock을 자동으로 release/reacquire.
			- `pthread_mutex_unlock(&m);`
		- signal side:
			- `pthread_mutex_lock(&m);`
			- `pthread_cond_signal(&c);`
			- `pthread_mutex_unlock(&m);`
		- 항상 **mutex를 잡은 상태**에서 signal/wait 하는 것이 안전한 관례.

### Joining Threads — 잘못된 시도들로 본 CV 사용법 {toggle="true"}
	#### 1차 시도 — state 변수 없이 CV만 사용 (BROKEN) {toggle="true"}
		- 코드 골자:
			- `thread_join()` → `lock; cond_wait(&c, &m); unlock;`
			- `thread_exit()` → `lock; cond_signal(&c); unlock;`
		- 문제: child가 **먼저 실행**해서 signal을 보낸 뒤 종료하면, parent가 나중에 wait를 호출했을 때 깨워 줄 thread가 없음 → 영원히 잠.
		- 교훈: **signal은 history가 없다** → 누적되는 상태(state variable)가 필요.
	#### 2차 시도 — done 변수 추가, 단 lock 없이 signal (BROKEN) {toggle="true"}
		- `int done = 0;`
		- `thread_exit()` → `done = 1; cond_signal(&c);` (lock 없음)
		- `thread_join()` → `lock; if (done == 0) cond_wait(&c, &m); unlock;`
		- race condition: parent가 `done == 0`을 보고 wait 직전에 preempt → child가 `done = 1` 후 signal → parent가 깨어나서 wait 진입 → 영원히 잠 (lost wakeup).
		- 교훈: **signal/wait는 lock을 잡은 상태에서** 해야 한다.
	#### 3차 시도 — lock + done + while (CORRECT) {toggle="true"}
		- `thread_exit()`:
			- `lock; done = 1; cond_signal(&c); unlock;`
		- `thread_join()`:
			- `lock; while (done == 0) cond_wait(&c, &m); unlock;`
		- 세 가지 원칙이 모두 갖춰짐:
			- **state variable** `done` 으로 "이미 일어난 이벤트"를 기록.
			- **lock을 잡고** signal/wait — race 차단.
			- **while loop**로 wait 종료 후에도 조건을 재검사 (Mesa semantics 대응).

### Bounded Buffer with CVs/Mutexes {toggle="true"}
	#### 자료 구조 {toggle="true"}
		- `mutex_t m;`
		- `cond_t not_full, not_empty;` — **CV는 반드시 둘**.
		- `int in, out, count;` — circular buffer 인덱스와 현재 원소 수.
	#### Producer {toggle="true"}
		- `lock(&m);`
		- `while (count == N) cond_wait(&not_full, &m);` — 가득 차 있으면 자리 날 때까지 잠.
		- `buffer[in] = data; in = (in+1) % N; count++;`
		- `cond_signal(&not_empty);` — 소비자에게 "비어있지 않다" 알림.
		- `unlock(&m);`
	#### Consumer {toggle="true"}
		- `lock(&m);`
		- `while (count == 0) cond_wait(&not_empty, &m);` — 비어 있으면 잠.
		- `data = buffer[out]; out = (out+1) % N; count--;`
		- `cond_signal(&not_full);` — 생산자에게 "가득 차지 않았다" 알림.
		- `unlock(&m);`
	#### 왜 CV가 두 개여야 하는가 {toggle="true"}
		- CV가 하나뿐이면 producer가 `signal`했을 때 **다른 producer**를 깨워버릴 수 있음 → 모든 thread가 잠드는 deadlock 가능.
		- 대기 조건이 두 종류(`buffer 가득 참` vs `buffer 비어 있음`)이므로 **각 조건마다 CV를 분리**해야 함.

### Using Broadcast — Covering Condition {toggle="true"}
	#### 문제 상황 {toggle="true"}
		- signaler가 **어느 thread를 깨워야 할지 알 수 없는** 경우가 있음.
		- 예: 가변 크기 메모리 할당기. 여러 thread가 서로 다른 크기를 요청하며 대기 중인데, free된 영역이 어떤 요청을 만족시킬 수 있는지 signaler가 모름.
	#### 해법: broadcast로 전부 깨우기 {toggle="true"}
		- `free(p, size)`:
			- `lock(&m);`
			- `bytesLeft += size;`
			- `cond_broadcast(&c);` — 깨워서 각자 다시 검사하게 함.
			- `unlock(&m);`
		- `allocate(size)`:
			- `lock(&m);`
			- `while (bytesLeft < size) cond_wait(&c, &m);`
			- `void *ptr = …; bytesLeft -= size;`
			- `unlock(&m); return ptr;`
		- 깨어난 thread들은 각자 조건을 재검사 → 자기 조건이 안 맞으면 다시 잠.
	#### 비용과 trade-off {toggle="true"}
		- 불필요한 context switch가 늘어남 — broadcast로 깨운 thread 대부분이 자기 조건이 안 맞아 다시 잠.
		- 그래도 **정확성**을 보장 — signal로는 잘못된 thread를 깨워 deadlock이 날 수 있는 상황에서 안전한 선택.
		- **"covering condition"** — 모든 가능한 조건을 한 CV가 "덮어주는" 형태로 처리.

### Semaphore vs Mutex + CV — 표현력 등가성 {toggle="true"}
	#### 두 추상화는 표현력 측면에서 동치 {toggle="true"}
		- semaphore로 monitor+CV를 구현 가능 (17강 Hoare 변환).
		- 반대로 mutex+CV로 semaphore를 구현 가능 — 이 절의 주제.
	#### Semaphore를 Mutex+CV로 구현 {toggle="true"}
		- 구조:
			```
			typedef struct sema_t {
				int v;
				cond_t c;
				mutex_t m;
			} sema_t;
			```
		- `sema_init(s, v)` — `s->v = v; cond_init; mutex_init;`
		- `sema_wait(s)`:
			- `lock(&s->m);`
			- `while (s->v <= 0) cond_wait(&s->c, &s->m);`
			- `s->v--;`
			- `unlock(&s->m);`
		- `sema_signal(s)`:
			- `lock(&s->m);`
			- `s->v++;`
			- `cond_signal(&s->c);`
			- `unlock(&s->m);`
		- 핵심: `v`가 **state variable** 역할 — semaphore의 카운터 의미론을 CV의 lost-signal 의미론 위에서 유지.

### xv6: Sleeplock — 커널의 CV 비슷한 lock {toggle="true"}
	#### 구조 {toggle="true"}
		- `struct sleeplock { uint locked; struct spinlock lk; char *name; int pid; };`
		- 안에 **spinlock**(`lk`)을 가지고 있는 것이 핵심 — 내부 상태(`locked`, `pid`)를 보호.
	#### `acquiresleep(lk)` {toggle="true"}
		- `acquire(&lk->lk);` — spinlock으로 보호 진입.
		- `while (lk->locked) sleep(lk, &lk->lk);` — 이미 잡혀 있으면 잠 (자기 자신을 channel 로 사용).
		- `lk->locked = 1; lk->pid = myproc()->pid;`
		- `release(&lk->lk);`
	#### `releasesleep(lk)` {toggle="true"}
		- `acquire(&lk->lk);`
		- `lk->locked = 0; lk->pid = 0;`
		- `wakeup(lk);` — channel `lk`로 대기 중인 thread 모두 깨움 (broadcast).
		- `release(&lk->lk);`
	#### Spinlock vs Sleeplock {toggle="true"}
		- spinlock: 짧은 critical section, busy-wait, interrupt off — 인터럽트 컨텍스트에서도 안전.
		- sleeplock: 긴 critical section (e.g. disk I/O 기다림), 잠들 수 있음 — process 컨텍스트에서만.

### xv6: sleep / wakeup — 가장 원초적인 CV 프리미티브 {toggle="true"}
	#### `sleep(void *chan, struct spinlock *lk)` {toggle="true"}
		- `chan`은 wait queue를 식별하는 임의의 포인터(주소). 같은 chan에서 자는 모두를 `wakeup`이 깨움.
		- 동작:
			- `acquire(&p->lock);` — proc 자체의 lock 잡기.
			- `release(lk);` — 외부 lock 풀기 (CV의 `wait`처럼 lock 양도).
			- `p->chan = chan; p->state = SLEEPING; sched();` — scheduler에 yield.
			- 깨어난 후: `p->chan = 0; release(&p->lock); acquire(lk);` — 외부 lock 복구.
		- 두 개의 lock(`p->lock`, 외부 `lk`)을 교차로 잡는 이유 — race 없이 외부 lock release와 sleep 등록을 원자화.
	#### `wakeup(void *chan)` {toggle="true"}
		- 전체 process table 순회:
			- 각 `p`에 대해 `acquire(&p->lock);`
			- `if (p->state == SLEEPING && p->chan == chan) p->state = RUNNABLE;`
			- `release(&p->lock);`
		- 효과적으로 **broadcast** — `chan`에서 자던 모든 process를 깨움. signal은 별도로 구분되지 않음.
		- 깨어난 thread는 `while` loop로 자기 조건을 다시 확인해야 함 (Mesa semantics).

### Summary — Synchronization Primitives 총정리 {toggle="true"}
	#### Disabling Interrupts {toggle="true"}
		- 커널 / 단일 CPU 한정.
		- 가장 단순하지만 multiprocessor에서 무용지물.
	#### Spinlock {toggle="true"}
		- busy waiting 기반, atomic instruction(`xchg`, `CAS` 등)으로 구현.
		- 짧은 critical section에 적합.
	#### Semaphore {toggle="true"}
		- binary semaphore = mutex (lock).
		- counting semaphore — 자원 개수 추적.
		- history(누적)가 있는 것이 CV와의 차이.
	#### Monitor {toggle="true"}
		- **언어 차원의 구조** — mutual exclusion이 자동.
		- condition variable과 함께 쓰여 조건 대기 표현.
	#### Mutex + Condition Variable {toggle="true"}
		- Pthreads 등 system library에서 채택하는 형태.
		- monitor의 의미를 사용자 코드가 명시적으로 조립.
		- **Rule of thumb**: 항상 `while` loop로 조건 검사, 항상 lock 잡고 signal/wait.
