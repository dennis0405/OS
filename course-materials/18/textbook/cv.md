### OSTEP Chapter 30 — Condition Variables {toggle="true"}
	#### 도입: 조건을 기다리는 문제 (CRUX) {toggle="true"}
		- multi-threaded program에서 **어떤 조건이 참이 될 때까지** thread가 기다려야 하는 경우는 흔함.
		- 예: 부모가 자식 thread의 완료를 기다리는 join.
		- 단순한 해법인 spin-wait:
			```
			while (done == 0)
				;
			```
		- 정확하지만 **CPU를 낭비**하고, 어떤 경우에는 정확하지조차 않음.
		- 진짜 필요한 것은 thread를 **잠재웠다가** 조건이 참이 되면 깨우는 메커니즘.
	#### Condition Variable의 정의 {toggle="true"}
		- 1965년 Dijkstra의 "private semaphores" → 이후 Hoare가 monitor 연구에서 *condition variable*이라 이름 붙임.
		- CV는 **명시적인 큐**: 조건이 만족되지 않은 thread는 이 큐에서 잠.
		- 다른 thread가 상태를 변경한 뒤 **signal**로 큐의 thread를 하나(또는 broadcast로 전부) 깨움.
		- POSIX 인터페이스:
			- `pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m);`
			- `pthread_cond_signal(pthread_cond_t *c);`
	#### wait의 핵심 의미 {toggle="true"}
		- `wait`는 mutex를 인자로 받음 — 호출 시점에 **mutex가 잡혀 있어야 함**.
		- 책임:
			- (a) lock release.
			- (b) caller를 atomic하게 sleep 상태로.
			- (c) 깨어날 때 lock을 다시 잡고 return.
		- (a)와 (b)가 **원자적**이라는 점이 핵심 — 그 사이에 다른 thread가 끼어들어 signal을 놓치는 일을 막음.
	#### Join 문제 — Correct Solution {toggle="true"}
		- 자료:
			- `int done = 0;`
			- `pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;`
			- `pthread_cond_t  c = PTHREAD_COND_INITIALIZER;`
		- `thr_exit()`:
			- `lock(&m); done = 1; cond_signal(&c); unlock(&m);`
		- `thr_join()`:
			- `lock(&m); while (done == 0) cond_wait(&c, &m); unlock(&m);`
		- 두 경우 모두 정확:
			- 부모가 먼저 도착하면: `done == 0` → wait → 자식이 signal → 깨어남.
			- 자식이 먼저 끝나면: `done == 1` → while 통과, wait 없이 진행.
	#### state 변수가 필요한 이유 {toggle="true"}
		- state 변수 `done` 없이 단지 `cond_wait(&c, &m)`와 `cond_signal(&c)`만 쓴다면?
		- 자식이 먼저 끝나서 signal을 보냈는데 **대기자가 없으면 signal은 사라짐**.
		- 그 후 부모가 join을 호출 → wait → 영원히 잠.
		- 교훈: **CV에는 history가 없다**. 어떤 사건이 이미 일어났는지를 별도의 상태(`done`)로 기억해야 함.
	#### lock을 잡고 signal/wait 해야 하는 이유 {toggle="true"}
		- `done = 1; cond_signal(&c);`를 lock 없이 호출한다면?
		- 부모가 `done == 0`을 확인하고 wait 직전 preempt → 자식이 `done = 1` 후 signal → 부모가 wait 진입 → **lost wakeup**.
		- TIP: **항상 lock을 잡은 채로 signal과 wait를 호출하라.**
		- wait의 경우 lock은 의미상 필수(`wait`가 release하므로). signal은 엄밀히는 모든 경우에 필수는 아니지만, **습관적으로 lock 잡고 호출**하는 것이 가장 안전.
	#### TIP: 항상 while을 써라 (not if) {toggle="true"}
		- 조건 검사는 `while`로 — `if`로는 깨어났을 때 조건이 깨질 수 있는 경우를 못 잡음.
		- Mesa semantics에서는 signal이 **힌트**일 뿐이므로 wait에서 돌아왔다고 해서 조건이 참임이 보장되지 않음.
		- `while`이면 안전하고, 어떤 경우에도 틀리지 않음 — 시스템 프로그래밍의 안전 규칙.

### Producer / Consumer (Bounded Buffer) 문제 {toggle="true"}
	#### 문제 소개 {toggle="true"}
		- Dijkstra가 처음 제안한 동기화 고전 문제.
		- producer가 데이터를 buffer에 넣고, consumer가 꺼냄. buffer는 유한 크기.
		- 실제 예: 멀티스레드 웹 서버의 요청 큐, `grep foo file.txt | wc -l` 같은 UNIX pipe.
		- buffer가 공유 자원이므로 **mutual exclusion + 조건 동기화**가 동시에 필요.
	#### `put`/`get` 루틴 (단일 슬롯 버전) {toggle="true"}
		- `int buffer; int count = 0;`
		- `put(int value)`:
			- `assert(count == 0); count = 1; buffer = value;`
		- `get()`:
			- `assert(count == 1); count = 0; return buffer;`
		- 가득 찬 버퍼에 put하거나 빈 버퍼에서 get하면 assert 실패.
	#### 시도 1: Single CV + `if` (BROKEN) {toggle="true"}
		- producer/consumer 양쪽 모두 같은 `cond`로 signal/wait, 조건 검사를 `if`로.
		- consumer 두 개(`Tc1`, `Tc2`)와 producer 하나(`Tp`)인 경우:
			- `Tc1`이 wait에서 잠, producer가 buffer 채우고 signal → `Tc1` ready.
			- 그러나 ready ≠ running. 그 사이에 `Tc2`가 sneak in해서 buffer를 비워 버림.
			- `Tc1`이 깨어나서 `get`을 호출 → buffer가 비어 있음 → assertion fail.
		- 원인: **Mesa semantics** — signal은 "상태가 바뀌었다"는 **힌트**일 뿐, 깨어난 thread가 실행될 때까지 상태가 유지된다는 보장이 없음.
		- Hoare semantics는 깨어난 thread가 즉시 실행되도록 보장하지만 구현이 어려워 거의 모든 실제 시스템은 Mesa를 채택.
	#### 시도 2: Single CV + `while` (여전히 BROKEN) {toggle="true"}
		- `if`를 `while`로 바꾸면 위 문제는 해결됨 — 깨어났을 때 조건을 재검사.
		- 그러나 새로운 문제: **잘못된 종류의 thread를 깨울 수 있음**.
		- 시나리오:
			- 두 consumer `Tc1, Tc2`가 모두 잠.
			- producer가 buffer를 채우고 signal → `Tc1` 깨어남, buffer 비움, `signal(&cond)` 호출.
			- 그런데 그 signal이 producer가 아니라 다른 **consumer `Tc2`**를 깨움 → `Tc2`는 buffer 비어있음을 확인하고 다시 잠.
			- 결국 모든 thread가 자고 있음 — **deadlock**.
		- 원인: CV가 하나뿐이라 consumer가 producer만 깨울 수 있다는 보장이 없음.
	#### 최종 해법: Two CVs + `while` {toggle="true"}
		- `cond_t empty, fill;` 두 개의 CV를 둠.
		- producer:
			- `lock; while (count == MAX) wait(&empty, &m); put(i); signal(&fill); unlock;`
		- consumer:
			- `lock; while (count == 0) wait(&fill, &m); get(); signal(&empty); unlock;`
		- 의미:
			- producer는 `empty`에서 기다리고 `fill`에 signal.
			- consumer는 `fill`에서 기다리고 `empty`에 signal.
		- 효과: **consumer가 다른 consumer를 깨우는 일이 구조적으로 불가능**. producer↔consumer 사이에서만 signal이 흐름.
	#### 일반화: 크기 MAX의 circular buffer {toggle="true"}
		- 자료:
			- `int buffer[MAX]; int fill_ptr = 0; int use_ptr = 0; int count = 0;`
		- `put`/`get`:
			- `put(v): buffer[fill_ptr] = v; fill_ptr = (fill_ptr+1) % MAX; count++;`
			- `get(): tmp = buffer[use_ptr]; use_ptr = (use_ptr+1) % MAX; count--; return tmp;`
		- 동기화 코드는 단일 슬롯 버전과 **완전히 동일** — 조건만 `count == MAX`(가득)와 `count == 0`(빔)으로 자연스럽게 일반화됨.

### Covering Conditions (Broadcast) {toggle="true"}
	#### 동기 부여: 누구를 깨워야 할지 모를 때 {toggle="true"}
		- Lampson & Redell의 사례: 가변 크기 메모리 할당기.
		- 여러 thread가 각자 다른 크기를 요청하며 wait — `allocate(100)`, `allocate(10)`, 등등.
		- `free(p, size)`가 호출되어 일부 메모리가 풀렸을 때, 그 메모리로 어떤 요청을 만족시킬 수 있는지 signaler가 알 수 없음.
	#### 해법: `cond_broadcast` {toggle="true"}
		- 한 thread만 깨우는 대신 **전부 깨우고** 각자 조건을 재검사하게 함.
		- 코드:
			```
			void free(void *p, int size) {
				lock(&m);
				bytesLeft += size;
				cond_broadcast(&c);
				unlock(&m);
			}
			void *allocate(int size) {
				lock(&m);
				while (bytesLeft < size)
					cond_wait(&c, &m);
				void *ptr = ...; bytesLeft -= size;
				unlock(&m);
				return ptr;
			}
			```
		- 자신의 조건이 충족되지 않는 thread는 `while`로 다시 잠 → 정확성 유지.
	#### Trade-off {toggle="true"}
		- 정확성: ✓ (signal로 잘못된 thread만 깨워 deadlock나는 위험이 없음).
		- 성능: 불필요한 context switch가 발생 — 깨어났다가 다시 자는 thread 다수.
		- 따라서 **다른 모든 해법이 어려울 때**의 도구로 사용. 가능하면 specific CV(예: two-CV 패턴)를 분리하는 게 우선.
	#### 일반화된 표현: covering condition {toggle="true"}
		- 한 CV가 가능한 여러 조건을 "덮어주는(cover)" 형태 → covering condition.
		- 깨어난 thread들이 각자 자기 조건을 검사하므로 정확하지만, 전형적으로 효율보다 단순성을 위해 사용.

### 요약 — Condition Variables {toggle="true"}
	#### 핵심 규칙 {toggle="true"}
		- 조건을 기다릴 때는 항상 **state variable + while + lock + signal/wait** 네 가지를 함께 갖춰라.
		- `while`은 Mesa semantics를 안전하게 다루는 표준 패턴.
		- signal로 부족하면(누구를 깨워야 할지 모를 때) `broadcast`로 후퇴.
	#### Hoare vs Mesa semantics {toggle="true"}
		- Hoare(1974): signal 시 깨어난 thread가 즉시 실행. 추론은 깔끔하나 구현이 복잡.
		- Mesa(Lampson & Redell, 1980): signal은 단지 ready 큐로 옮길 뿐 — "hint, not a guarantee".
		- 거의 모든 실제 시스템(POSIX, Java 등)은 Mesa를 채택.
	#### Producer/Consumer 정리 {toggle="true"}
		- 단일 CV + `if`: Mesa semantics 때문에 깨진다.
		- 단일 CV + `while`: 같은 종류 thread 깨움 문제로 깨진다.
		- **두 개의 CV + `while`**: 정확하고 효율적인 표준 해법.

### 참고 문헌 {toggle="true"}
	#### OSTEP Chapter 30 출처 {toggle="true"}
		- Remzi & Andrea Arpaci-Dusseau, *Operating Systems: Three Easy Pieces*, Chapter 30 (Condition Variables).
		- 인용되는 핵심 논문:
			- C.A.R. Hoare, *Monitors: An Operating System Structuring Concept*, CACM 1974.
			- B. Lampson & D. Redell, *Experience with Processes and Monitors in Mesa*, CACM 1980.
			- E.W. Dijkstra, *Cooperating Sequential Processes*, 1968 (private semaphores).
