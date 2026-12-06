/* Test board's ordinary, non-nesting machine interrupt entry. */
extern void TestIrqDispatch(void);
__attribute__((interrupt("machine"))) void TestIrqEntry(void)
{
	TestIrqDispatch();
}
