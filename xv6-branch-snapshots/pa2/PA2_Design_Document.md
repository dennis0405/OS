# Design Document

## 개요

이번 과제에서는 `misa()`와 `reset()` 시스템 콜을 xv6에 구현하였다.  
이 두 기능은 모두 M-mode 권한이 필요하다.

- `misa`는 machine-level CSR이므로 S-mode에서 직접 읽을 수 없다.
- `reset`은 QEMU finisher MMIO 주소에 접근해야 하므로 M-mode에서 처리해야 한다.

따라서 전체 설계는 기존 xv6의 일반적인 시스템 콜 흐름은 그대로 유지하면서,  
`misa`와 `reset`에 대해서만 S-mode에서 M-mode로 한 번 더 올라가는 별도의 경로를 추가하는 방식으로 구성하였다.

---

## 1. Skeleton 기반으로 확인 가능한 흐름

### 1.1 Boot부터 shell 실행까지의 흐름

부팅 시 각 hart는 `entry.S`의 `_entry`에서 시작하고, hart별 스택을 설정한 뒤 M-mode의 `start()`로 진입한다.  
`start()`는 S-mode 커널 실행을 위한 초기 설정을 수행한 후 `mret`을 사용하여 S-mode의 `main()`으로 이동한다.

`main()`에서는 CPU 0이 전역 커널 초기화를 담당하고, 다른 hart들은 초기화가 끝날 때까지 대기한다.  
초기화가 완료되면 모든 CPU는 `scheduler()`에 진입한다.

이후 첫 번째 user process가 생성되고, 해당 프로세스는 `/init`을 실행한다.  
`/init`은 다시 shell(`sh`)을 실행하며, 사용자는 shell에서 `misa` 또는 `reset` 명령을 입력할 수 있다.

### 1.2 `misa` 호출부터 Supervisor Mode 시스템 콜 처리까지의 흐름

사용자가 shell에서 `misa`를 입력하면 shell은 `fork()`와 `exec()`를 통해 `misa` 사용자 프로그램을 실행한다.  
이 프로그램은 user-level의 `misa()` 시스템 콜 stub을 호출한다.

stub은 시스템 콜 번호를 `a7`에 넣고 `ecall`을 실행한다.  
그러면 trap이 U-mode에서 S-mode로 전달되고, 흐름은 `uservec` -> `usertrap()` -> `syscall()` 순서로 진행된다.

`syscall()`은 `a7`에 있는 시스템 콜 번호를 읽고, `SYS_misa`에 해당하는 `sys_misa()`를 호출한다.

### 1.3 `reset` 호출부터 Supervisor Mode 시스템 콜 처리까지의 흐름

`reset`도 기본적인 흐름은 `misa`와 동일하다.

shell이 `reset` 사용자 프로그램을 실행하면, 해당 프로그램의 시스템 콜 stub이 `ecall`을 발생시킨다.  
이후 trap은 `uservec`, `usertrap()`, `syscall()`을 거쳐 S-mode 커널 코드로 들어온다.

`syscall()`은 시스템 콜 번호를 확인한 뒤 `SYS_reset`에 해당하는 `sys_reset()`을 호출한다.

---

## 2. 실제 구현 내용

### 2.1 M-mode trap 처리를 위한 boot 단계 수정

`misa`와 `reset`을 지원하기 위해, 부팅 단계에서 M-mode trap 처리를 위한 준비를 추가하였다.

핵심 아이디어는 다음과 같다.

- M-mode trap handler로 `machinevec`를 설정한다.
- 대부분의 trap은 기존처럼 S-mode로 delegation한다.
- 하지만 S-mode의 `ecall`만은 `medeleg`에서 제외한다.

이렇게 하면 이후 커널이 S-mode에서 `ecall`을 실행했을 때, 해당 trap은 S-mode에서 처리되지 않고 M-mode의 `machinevec`로 전달된다.

즉, S-mode 커널이 필요한 경우 의도적으로 M-mode 서비스 요청을 보낼 수 있는 경로를 만든 것이다.

### 2.2 `mcall` 구현: S-mode에서 M-mode로 이동하는 내부 호출 경로

`mcall()`은 supervisor-to-machine call 역할을 하는 작은 내부 인터페이스로 구현하였다.

동작 방식은 다음과 같다.

- `a0`에는 machine call 종류를 넣는다 (`MCALL_MISA`, `MCALL_RESET`)
- `a1`에는 필요한 인자를 넣는다
- S-mode에서 `ecall`을 실행한다
- S-mode `ecall`은 delegation되지 않았으므로 trap이 M-mode로 올라간다
- M-mode의 `machinevec`가 trap 원인과 `a0` 값을 확인하여 적절한 작업을 수행한다
- 작업이 끝나면 `mret`으로 다시 S-mode로 복귀한다

즉, `mcall()`은 S-mode와 M-mode 사이의 간단한 내부 ABI 역할을 한다.

### 2.2.1 `sys_misa` 구현

`sys_misa()`는 먼저 사용자 버퍼 주소를 시스템 콜 인자로 전달받는다.

그 다음 `mcall(MCALL_MISA, 0, &val)`을 호출한다.  
M-mode의 `machinevec`는 `MCALL_MISA` 요청임을 확인한 뒤 `misa` CSR을 읽고, 그 값을 반환 레지스터를 통해 S-mode로 돌려준다.

이후 `sys_misa()`는 S-mode로 복귀한 뒤, `copyout()`을 사용하여 읽어온 `misa` 값을 사용자 버퍼에 복사한다.  
중간 단계에서 실패가 발생하면 시스템 콜은 `-1`을 반환한다.

### 2.2.2 `sys_reset` 구현

`sys_reset()`은 `mcall(MCALL_RESET, 0, 0)`을 호출한다.

M-mode의 `machinevec`는 `MCALL_RESET` 요청을 확인한 뒤, QEMU finisher 주소 `0x100000`에 `0x7777`을 저장한다.  
이 동작은 QEMU에서 시스템 리셋 요청으로 해석된다.

정상적으로 리셋이 이루어지면 시스템이 즉시 재시작되므로 원래 호출한 코드로 복귀하지 않는다.  
만약 실행이 다시 돌아온다면 실패로 간주하고 `-1`을 반환하도록 하였다.

### 2.3 반환값 전달 구조

반환값은 총 세 단계를 거쳐 전달된다.

먼저 M-mode가 결과를 레지스터에 기록하고 `mret`으로 S-mode에 복귀한다.  
그 다음 S-mode의 `mcall()`이 레지스터 값을 받아 해석하고, `misa()`의 경우에는 이를 다시 사용자 메모리로 복사한다.  
마지막으로 xv6의 일반적인 시스템 콜 복귀 경로를 통해 U-mode로 돌아간다.

결과적으로:

- `misa()`는 성공 시 `0`을 반환하고, 읽어온 `misa` 값을 사용자 버퍼에 저장한다
- `reset()`은 성공 시 시스템이 재시작되므로 일반적으로 반환하지 않는다
- 실패한 경우에는 `-1`이 사용자에게 전달된다

---

## 결론

이번 구현은 xv6의 기존 U-mode -> S-mode 시스템 콜 흐름은 그대로 유지하면서,  
M-mode가 필요한 기능에 대해서만 S-mode -> M-mode 경로를 추가하는 방식으로 구성하였다.

이 설계의 장점은 다음과 같다.

- 기존 시스템 콜 구조를 크게 변경하지 않는다
- `misa`와 `reset`에 대해서만 추가 권한 상승 경로를 사용한다
- M-mode 처리를 `machinevec`에 집중시켜 구조를 단순하게 유지할 수 있다
