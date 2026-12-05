#ifndef NOVA_SELFTEST_H
#define NOVA_SELFTEST_H
int selftest_run(void); /* 0 = OK */
const char *selftest_name(int code);
#endif
