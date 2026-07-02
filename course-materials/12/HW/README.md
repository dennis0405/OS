# 12강 HW

## Threads Intro

위치: `threads-intro/`

OSTEP Chapter 26, *Concurrency: An Introduction*의 Homework (Simulation) 자료다.

- 원본 simulator와 assembly 파일은 `threads-intro/` 안에 있다.
- 한국어 문제 번역은 `threads-intro/QUESTIONS.ko.md`에 있다.
- 직접 실행하지 않고 눈으로 풀 때는 `loop.s`, `looping-race-nolock.s`, `wait-for-me.s`를 읽고 register와 memory 변화를 손으로 추적하면 된다.

참고 실행 형식:

```bash
cd 12/HW/threads-intro
python3 ./x86.py -p loop.s -t 1 -i 100 -R dx
```

## Threads API

위치: `threads-api/`

OSTEP Chapter 27, *Interlude: Thread API*의 Homework (Code) 자료다.

- 원본 C 예제와 Makefile은 `threads-api/` 안에 있다.
- 한국어 문제 번역, source code, 정답 토글은 `threads-api/QUESTIONS.ko.md`에 있다.
- 이 과제는 `helgrind`가 data race와 lock-order 문제를 어떻게 잡는지 이해하는 데 초점이 있다.

참고 실행 형식:

```bash
cd 12/HW/threads-api
make
valgrind --tool=helgrind ./main-race
```
