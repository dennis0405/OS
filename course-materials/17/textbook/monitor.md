### 참고 — Monitor에 대한 교재 내용 {toggle="true"}
	#### OSTEP에 별도 Monitor 챕터가 없는 이유 {toggle="true"}
		- OSTEP (Three Easy Pieces)은 `Lock` + `Condition Variable`을 직접 다루는 챕터(Chapter 28/30)는 있지만, **언어 수준의 Monitor 추상화**를 따로 다루지 않음.
		- 이는 현대 시스템 코드(C/Linux)가 대부분 mutex + CV를 명시적으로 사용하기 때문.
		- 수업 자료 자체가 **Silberschatz, *Operating System Concepts*** 의 그림과 설명을 인용하고 있으므로, 교재로는 Silberschatz의 monitor 챕터를 보는 것이 정석.
	#### Silberschatz가 다루는 Monitor 핵심 요점 {toggle="true"}
		- monitor는 **공유 자료구조 + 그 위의 procedure + 동기화**를 하나의 ADT로 캡슐화하는 **언어 구조**.
		- monitor 내부에는 한 번에 **하나의 process**만 활성 (자동 mutual exclusion).
		- 부족한 동기화 표현력을 보완하기 위해 `condition` 타입을 두고, 각 condition은 자신의 wait queue를 가짐.
		- condition 연산은 `x.wait()` / `x.signal()` 두 가지.
		- `signal`은 누군가 대기 중일 때만 효과가 있으며, 대기자가 없으면 무시됨 — semaphore와 다른 핵심 차이.
	#### Hoare Semantics (Original) {toggle="true"}
		- 1974년 C.A.R. Hoare가 제안한 원조 monitor.
		- `signal(c)` 호출 시 signaler는 즉시 잠시 yield하고, 깨어난 waiter가 즉시 실행됨.
		- waiter는 깨어난 순간 자신이 기다리던 조건이 **참**임을 보장받음.
		- 이론적으로 깔끔하지만 구현이 복잡하고 성능 손해가 있음.
	#### Mesa Semantics (Practical) {toggle="true"}
		- Xerox PARC의 Mesa 언어에서 도입한 변형 (1980).
		- `signal`은 waiter를 ready 상태로 만들 뿐, signaler가 계속 실행.
		- waiter는 깨어났을 때 **조건을 다시 검사**해야 함 → 표준 패턴은 `while (!cond) wait();`
		- Java의 `synchronized` + `wait`/`notify`, POSIX의 `pthread_cond_*` 모두 **Mesa semantics**를 따름.
		- "signal is a hint, not a guarantee" — Lampson & Redell.
	#### Hoare ↔ Semaphore 동치성 {toggle="true"}
		- Hoare style monitor는 semaphore만으로 정확히 구현 가능 (수업에서 본 변환).
		- 핵심은 `next`/`next_count`로 signal 시 signaler가 잠시 양보할 자리를 마련하는 것.
		- 반대로 semaphore를 monitor + CV로 구현하는 것도 가능 (OSTEP Chapter 31의 *Zemaphore*).
		- 즉, 두 추상화는 **표현력 측면에서 등가**이고, 다만 **사용 편의성**에서 차이가 큼.
	#### 추가 참고 자료 {toggle="true"}
		- Hoare, *Monitors: An Operating System Structuring Concept*, CACM 1974.
		- Lampson & Redell, *Experience with Processes and Monitors in Mesa*, CACM 1980.
		- Silberschatz, *Operating System Concepts*, Chapter on Synchronization (Section on Monitors).
		- OSTEP Chapter 30 (Condition Variables) — Monitor 구조 없이 lock + CV로 같은 패턴 구현.
