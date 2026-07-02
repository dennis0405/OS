### OSTEP Chapter 26 - Concurrency: An Introduction {toggle="true"}
	#### Thread라는 새 실행 추상화 {toggle="true"}
		- 지금까지의 process는 **하나의 PC(program counter)** 를 가진 실행 흐름으로 봤음.
		- Thread는 하나의 process 안에 **여러 실행 흐름**을 두는 추상화.
		- 각 thread는 자기만의 **PC, register set, stack**을 가짐.
		- 하지만 같은 process 안의 thread들은 **주소 공간을 공유**함.
		- 따라서 code, heap, global data, open file 등은 공유되고, stack/register는 thread별로 분리됨.
	#### Process context switch와 thread context switch {toggle="true"}
		- process switch에서는 PCB에 register를 저장하고, 다른 process의 page table/address space로 전환해야 함.
		- thread switch에서는 TCB(thread control block)에 register state를 저장/복원하지만, 같은 process 안이라면 **page table 전환이 필요 없음**.
		- 이 때문에 thread는 process보다 가볍게 여러 실행 흐름을 만들 수 있음.
	#### Multi-threaded address space {toggle="true"}
		- single-threaded process에는 stack이 하나만 있음.
		- multi-threaded process에는 thread마다 stack이 하나씩 있음.
		- stack에는 local variable, function argument, return value 등이 들어가므로 thread-private하게 동작.
		- 다만 여러 stack이 한 address space 안에 공존하므로, 단순한 heap-up / stack-down 구조는 덜 깔끔해짐.

### 26.1 Why Use Threads? {toggle="true"}
	#### 이유 1: Parallelism {toggle="true"}
		- multi-core machine에서 큰 배열 연산 같은 작업을 여러 CPU에 나눠 실행할 수 있음.
		- 기존 single-threaded program을 여러 CPU가 동시에 처리하도록 바꾸는 과정을 **parallelization**이라고 함.
		- thread는 같은 주소 공간을 공유하므로, shared data를 나눠 처리하는 병렬 프로그램을 만들기 쉬움.
	#### 이유 2: I/O overlap {toggle="true"}
		- 한 thread가 disk I/O, network I/O, page fault 등으로 block되어도 다른 thread가 계속 계산하거나 다른 I/O를 발행할 수 있음.
		- 즉, single program 안에서 computation과 I/O를 겹쳐 overall progress를 유지할 수 있음.
		- web server, database server 같은 server application에서 흔히 사용됨.
	#### Process 대신 thread를 쓰는 이유 {toggle="true"}
		- 여러 process도 병렬성과 I/O overlap을 만들 수 있음.
		- 하지만 process는 address space가 분리되어 있어 data sharing 비용이 큼.
		- thread는 같은 address space를 공유하므로 협력 작업에는 자연스럽고 저렴함.
		- 반대로 논리적으로 독립적이고 data sharing이 적은 작업은 process가 더 적절할 수 있음.

### 26.2 Thread Creation Example {toggle="true"}
	#### `pthread_create()`와 `pthread_join()` 흐름 {toggle="true"}
		- main thread가 두 thread를 만들고 각각 `"A"`, `"B"`를 출력하게 할 수 있음.
		- `pthread_create()`는 새 execution stream을 만들고, 지정한 routine을 실행하게 함.
		- `pthread_join()`은 특정 thread가 끝날 때까지 기다림.
		- 예제 전체에는 main thread, T1, T2의 세 실행 흐름이 존재.
	#### 실행 순서는 결정되어 있지 않음 {toggle="true"}
		- thread를 먼저 만들었다고 해서 반드시 먼저 실행되는 것은 아님.
		- T1이 먼저 실행될 수도 있고, T2가 먼저 실행될 수도 있으며, create 직후 바로 실행될 수도 있음.
		- 무엇이 다음에 실행될지는 OS scheduler의 결정에 달림.
		- 따라서 thread program은 가능한 interleaving을 고려해야 함.
	#### Thread creation을 이해하는 관점 {toggle="true"}
		- function call과 비슷하게 특정 routine을 실행하지만, caller가 routine 완료를 기다리는 구조가 아님.
		- 새 thread는 caller와 독립적으로 실행될 수 있음.
		- concurrency는 "언제 어떤 코드가 실행될지"를 예측하기 어렵게 만든다는 점에서 프로그램을 복잡하게 함.

### 26.3 Why It Gets Worse: Shared Data {toggle="true"}
	#### 공유 변수 `counter` 예제 {toggle="true"}
		- 두 thread가 global variable `counter`를 각각 10,000,000번 증가시키면 기대값은 20,000,000.
		- 하지만 실제 실행 결과는 19,345,221처럼 매번 다르게 틀릴 수 있음.
		- single processor에서도 timer interrupt와 context switch 때문에 같은 문제가 발생 가능.
	#### 핵심 원인 {toggle="true"}
		- `counter = counter + 1`은 source code 한 줄이지만 machine instruction 하나가 아님.
		- 일반적으로 다음 세 단계로 나뉨:
			```asm
			mov counter, %eax
			add $1, %eax
			mov %eax, counter
			```
		- 두 thread가 이 중간에 끼어들면 둘 다 같은 old value를 읽고 같은 new value를 써서 update 하나가 사라짐.
	#### Tool 사용의 중요성 {toggle="true"}
		- `objdump` 같은 disassembler를 쓰면 C 한 줄이 실제로 어떤 instruction sequence가 되는지 확인 가능.
		- concurrency bug는 source level만 보면 단순해 보여도 machine level interleaving을 보면 원인이 드러남.
		- gdb, valgrind, compiler warning 같은 도구도 systems programming에서 필수.

### 26.4 The Heart Of The Problem: Uncontrolled Scheduling {toggle="true"}
	#### Bad interleaving 예 {toggle="true"}
		- counter가 50이라고 하자.
		- T1이 counter를 register로 읽고 51까지 계산했지만 아직 memory에 저장하지 않음.
		- interrupt가 발생해 T2로 전환됨.
		- T2도 counter=50을 읽고 51을 memory에 저장.
		- 다시 T1이 실행되어 자기 register의 51을 memory에 저장.
		- 결과적으로 increment가 두 번 실행됐지만 counter는 52가 아니라 51.
	#### Race condition / data race {toggle="true"}
		- 실행 결과가 thread scheduling timing에 의존하는 상황.
		- 같은 program을 여러 번 실행해도 다른 결과가 나올 수 있음.
		- 이런 program을 **indeterminate**하다고 부름.
	#### Critical section {toggle="true"}
		- shared variable 또는 shared resource에 접근하고, 동시에 실행되면 안 되는 코드 영역.
		- counter update처럼 read-modify-write가 분리되어 있는 코드가 대표적.
		- critical section에 여러 thread가 동시에 들어가면 race가 발생.
	#### Mutual exclusion {toggle="true"}
		- 한 thread가 critical section 안에 있을 때 다른 thread가 들어오지 못하게 보장하는 성질.
		- race를 막고 deterministic한 결과를 만들기 위한 기본 요구사항.
		- 이후 lock, semaphore, condition variable 같은 synchronization primitive로 구현.

### 26.5 The Wish For Atomicity {toggle="true"}
	#### Atomic operation의 의미 {toggle="true"}
		- Atomic은 "as a unit", 즉 중간 상태가 관찰되지 않는 all-or-nothing 실행을 의미.
		- `counter++`를 하나의 atomic instruction으로 만들 수 있다면 중간 interrupt 문제는 사라짐.
		- 예: `memory-add address, 1` 같은 instruction이 hardware에서 atomic하게 보장된다면 counter update는 안전.
	#### 왜 모든 것을 hardware instruction으로 만들 수 없는가 {toggle="true"}
		- 간단한 add는 atomic instruction으로 지원할 수 있지만, B-tree update 같은 복잡한 자료구조 연산을 hardware instruction으로 만들 수는 없음.
		- 따라서 hardware는 일반적인 synchronization primitive를 만들 수 있는 작은 atomic instruction을 제공.
		- OS와 runtime은 이를 이용해 lock 같은 higher-level primitive를 구현.
	#### Synchronization support의 CRUX {toggle="true"}
		- Hardware는 어떤 atomic instruction을 제공해야 하는가?
		- OS는 thread sleep/wake, scheduling, blocking 같은 동작을 어떻게 지원해야 하는가?
		- Program은 이런 primitive를 어떻게 써야 correct하고 efficient한 concurrent code를 만들 수 있는가?

### 26.6 One More Problem: Waiting For Another {toggle="true"}
	#### Atomicity만으로는 부족함 {toggle="true"}
		- thread 간 상호작용은 shared data protection만 있는 것이 아님.
		- 어떤 thread가 다른 thread의 작업 완료를 기다려야 하는 경우도 흔함.
		- 예: disk I/O를 요청한 process/thread가 sleep하고, I/O 완료 후 wakeup되어야 함.
	#### Sleep / wakeup interaction {toggle="true"}
		- busy waiting만 하면 CPU를 낭비.
		- thread를 재웠다가 조건이 만족되면 깨우는 mechanism이 필요.
		- 이후 condition variable에서 이 문제를 자세히 다룸.

### 26.7 Summary: Why in OS Class? {toggle="true"}
	#### OS가 최초의 concurrent program {toggle="true"}
		- OS kernel은 interrupt, process scheduling, file system update 등을 다루는 본질적으로 concurrent한 program.
		- page table, process list, file system bitmap, inode 같은 kernel data structure는 shared resource.
		- interrupt나 다른 CPU가 중간에 끼어들 수 있으므로 kernel 내부에도 critical section이 많음.
	#### File append 예 {toggle="true"}
		- 두 process가 동시에 같은 file에 append한다고 하자.
		- OS는 새 block을 할당하고, inode pointer와 file size를 갱신해야 함.
		- bitmap과 inode update가 잘못 interleaving되면 file system metadata가 깨질 수 있음.
		- 따라서 concurrency control은 application만의 문제가 아니라 OS correctness의 핵심.
	#### 핵심 용어 정리 {toggle="true"}
		- **Critical section**: shared resource에 접근하는 코드 영역.
		- **Race condition / data race**: 여러 thread가 critical section에 동시에 들어가 결과가 timing에 의존하는 상황.
		- **Indeterminate program**: 실행마다 output이 달라질 수 있는 program.
		- **Mutual exclusion**: critical section에 한 번에 하나의 thread만 들어가도록 보장하는 성질.

### OSTEP Chapter 27 - Interlude: Thread API {toggle="true"}
	#### Chapter의 목적 {toggle="true"}
		- POSIX thread API의 핵심 부분을 빠르게 정리하는 reference 성격의 장.
		- 이후 lock과 condition variable 장에서 각 개념을 더 천천히 다룸.
		- **CRUX**: thread를 생성하고 제어하기 위해 OS/library는 어떤 interface를 제공해야 하는가?

### 27.1 Thread Creation {toggle="true"}
	#### `pthread_create()` signature {toggle="true"}
		- POSIX에서는 thread 생성을 다음 함수로 수행:
			```c
			#include <pthread.h>
			
			int pthread_create(pthread_t *thread,
			                   const pthread_attr_t *attr,
			                   void *(*start_routine)(void *),
			                   void *arg);
			```
		- `thread`: 생성된 thread를 이후 join/control할 수 있게 하는 `pthread_t` 객체.
		- `attr`: stack size, scheduling priority 같은 thread attribute. 기본값은 보통 `NULL`.
		- `start_routine`: 새 thread가 처음 실행할 function pointer.
		- `arg`: `start_routine`에 전달할 단일 인자.
	#### `void *`를 쓰는 이유 {toggle="true"}
		- `void *` 인자는 어떤 타입의 data든 pointer로 전달할 수 있게 해줌.
		- 여러 값을 넘기려면 struct에 묶어서 `arg`로 전달하고, thread routine 안에서 casting.
		- return value도 `void *`라서 필요하면 결과 struct pointer를 반환할 수 있음.
	#### Thread 생성 후 의미 {toggle="true"}
		- thread가 생성되면 같은 address space 안에 call stack을 가진 새로운 live execution entity가 생김.
		- 언제 실행될지는 scheduler에 달려 있음.

### 27.2 Thread Completion {toggle="true"}
	#### `pthread_join()` signature {toggle="true"}
		- 특정 thread가 끝날 때까지 기다리는 함수:
			```c
			int pthread_join(pthread_t thread, void **value_ptr);
			```
		- `thread`: 기다릴 대상 thread.
		- `value_ptr`: target thread가 반환한 값을 받을 위치. 필요 없으면 `NULL`.
	#### Return value를 받을 때의 주의점 {toggle="true"}
		- thread routine은 `void *`를 반환할 수 있음.
		- 반환할 data를 heap에 할당하면 join한 thread가 안전하게 읽고 free할 수 있음.
		- 절대 thread stack에 있는 local variable의 주소를 반환하면 안 됨:
			```c
			void *mythread(void *arg) {
			    myret_t oops;
			    oops.x = 1;
			    return (void *) &oops; // BAD
			}
			```
		- thread가 return하면 그 stack frame은 사라지므로 dangling pointer가 됨.
	#### 언제 join을 쓰는가 {toggle="true"}
		- parallel task를 여러 thread에 나눠 실행하고 모든 작업 완료 후 다음 단계로 넘어갈 때 사용.
		- 반대로 long-lived worker thread를 가진 web server처럼 계속 동작하는 program은 join이 필요 없을 수 있음.
		- create 직후 즉시 join만 한다면 사실상 procedure call과 다를 바가 적음.

### 27.3 Locks {toggle="true"}
	#### Mutex lock/unlock {toggle="true"}
		- POSIX thread library는 critical section 보호를 위해 mutex를 제공:
			```c
			int pthread_mutex_lock(pthread_mutex_t *mutex);
			int pthread_mutex_unlock(pthread_mutex_t *mutex);
			```
		- lock이 free이면 caller가 획득하고 critical section에 들어감.
		- 이미 다른 thread가 lock을 갖고 있으면 release될 때까지 block됨.
		- lock을 획득한 thread만 unlock해야 함.
	#### Lock initialization {toggle="true"}
		- mutex는 반드시 초기화해야 함.
		- Static initialization:
			```c
			pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
			```
		- Dynamic initialization:
			```c
			int rc = pthread_mutex_init(&lock, NULL);
			assert(rc == 0);
			```
		- 사용이 끝나면 `pthread_mutex_destroy()`를 호출하는 것이 원칙.
	#### Error checking과 wrapper {toggle="true"}
		- `pthread_mutex_lock()`과 `unlock()`도 실패할 수 있으므로 return code를 확인해야 함.
		- teaching code에서는 실패 시 assert/exit하는 wrapper를 자주 사용.
		- 실제 production code는 실패 원인에 맞게 복구하거나 적절히 처리해야 함.
	#### `trylock`과 `timedlock` {toggle="true"}
		- `pthread_mutex_trylock()`은 lock이 이미 잡혀 있으면 즉시 실패를 반환.
		- `pthread_mutex_timedlock()`은 timeout까지 기다리거나 lock을 획득하면 반환.
		- 일반적인 lock usage에서는 피하는 것이 좋지만, deadlock 회피/탐지 등 특수 상황에서 유용할 수 있음.

### 27.4 Condition Variables {toggle="true"}
	#### Condition variable의 역할 {toggle="true"}
		- 어떤 condition이 만족될 때까지 thread를 재웠다가, 다른 thread가 signal로 깨우는 synchronization primitive.
		- 대표 함수:
			```c
			int pthread_cond_wait(pthread_cond_t *cond,
			                      pthread_mutex_t *mutex);
			int pthread_cond_signal(pthread_cond_t *cond);
			```
		- condition variable은 항상 관련 mutex와 함께 사용해야 함.
	#### Wait pattern {toggle="true"}
		- 기다리는 쪽의 기본 구조:
			```c
			pthread_mutex_lock(&lock);
			while (ready == 0)
			    pthread_cond_wait(&cond, &lock);
			pthread_mutex_unlock(&lock);
			```
		- `pthread_cond_wait()`는 caller를 sleep시키면서 mutex를 release함.
		- 깨어나 return하기 전에는 mutex를 다시 acquire함.
		- 이 atomic release-and-sleep 동작이 lost wakeup을 막는 핵심.
	#### Signal pattern {toggle="true"}
		- 깨우는 쪽도 lock을 잡고 shared state를 변경한 뒤 signal:
			```c
			pthread_mutex_lock(&lock);
			ready = 1;
			pthread_cond_signal(&cond);
			pthread_mutex_unlock(&lock);
			```
		- `ready` 같은 state variable이 실제 조건을 저장하고, condition variable은 변화 사실을 알리는 통로.
	#### 왜 `while`인가 {toggle="true"}
		- wakeup은 "조건이 반드시 참"이라는 보장이 아니라 "무언가 바뀌었을 수도 있다"는 hint로 봐야 함.
		- 일부 pthread 구현은 spurious wakeup을 허용할 수 있음.
		- 따라서 wait에서 깨어난 뒤 condition을 반드시 다시 검사해야 하며, `if`가 아니라 `while`을 사용.
	#### 단순 flag spin을 피해야 하는 이유 {toggle="true"}
		- 다음처럼 flag만 보고 spin하면 CPU를 낭비함:
			```c
			while (ready == 0)
			    ;
			```
		- ad hoc synchronization은 bug가 나기 쉬움.
		- signal/wait가 필요한 경우 condition variable과 lock을 쓰는 것이 안전한 기본값.

### 27.5 Compiling and Running {toggle="true"}
	#### Compile option {toggle="true"}
		- pthread program은 header와 link option이 필요:
			```bash
			gcc -o main main.c -Wall -pthread
			```
		- `pthread.h`를 include하고, link line에 `-pthread`를 붙임.
		- compile이 된다고 concurrent logic이 correct하다는 뜻은 아님.

### 27.6 Thread API Guidelines {toggle="true"}
	#### 단순하게 유지하라 {toggle="true"}
		- lock이나 signal이 얽힌 코드는 최대한 단순해야 함.
		- tricky한 thread interaction은 bug를 만들 가능성이 높음.
	#### Thread interaction을 최소화하라 {toggle="true"}
		- thread들이 상호작용하는 경로가 많아질수록 reasoning이 어려워짐.
		- 필요한 interaction만 만들고 검증된 pattern을 사용.
	#### 초기화와 return code 확인 {toggle="true"}
		- lock과 condition variable은 반드시 초기화.
		- pthread API 호출의 return code를 확인.
		- wrapper는 예제 코드에서는 유용하지만, 실제 프로그램은 오류 처리를 더 신중히 해야 함.
	#### Argument/return value 전달 주의 {toggle="true"}
		- thread에 stack variable 주소를 넘기거나 stack object 주소를 반환하는 것은 위험할 수 있음.
		- thread마다 stack이 따로 있으므로, 공유 data는 heap 또는 global/shared location에 둬야 함.
	#### Signal에는 condition variable을 사용하라 {toggle="true"}
		- 단순 flag spin으로 signal을 흉내 내지 말 것.
		- condition variable은 성능과 correctness 측면에서 더 안전한 기본 도구.
		- 자세한 nuance는 `man pthread`와 이후 condition variable 장을 참고.

### 12강 TextBook 핵심 요약 {toggle="true"}
	#### Thread intro 핵심 {toggle="true"}
		- Thread는 process 안의 여러 execution stream.
		- Register/PC/stack은 thread마다 독립, address space와 heap/global data는 공유.
		- 장점은 parallelism과 I/O overlap.
		- 단점은 scheduling interleaving 때문에 shared data 접근이 어렵다는 것.
	#### Concurrency bug 핵심 {toggle="true"}
		- `counter++` 같은 단순한 연산도 machine instruction 여러 개로 나뉨.
		- context switch가 중간에 발생하면 lost update가 가능.
		- race condition을 막으려면 critical section을 mutual exclusion으로 보호해야 함.
	#### Pthread API 핵심 {toggle="true"}
		- `pthread_create()`로 thread를 만들고, `pthread_join()`으로 완료를 기다림.
		- `pthread_mutex_lock()` / `pthread_mutex_unlock()`으로 critical section을 보호.
		- `pthread_cond_wait()` / `pthread_cond_signal()`로 sleep/wakeup 조건 동기화를 구현.
		- condition wait는 반드시 mutex와 state variable, 그리고 `while` 재검사와 함께 써야 함.
