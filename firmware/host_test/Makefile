CORE=../components/glow_core
test: test_core
	./test_core
test_core: test_core.c $(wildcard $(CORE)/*.c) $(CORE)/include/glow_core.h
	gcc -std=c11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -I$(CORE)/include -o $@ test_core.c $(wildcard $(CORE)/*.c) -lm
clean:
	rm -f test_core
