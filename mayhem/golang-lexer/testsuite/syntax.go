package p

/* block
 comment */
import "fmt"

func f[T any](x ...int) (r chan<- map[string]*T) {
	s := `raw
string`
	r := '\u00e9'
	n := 0x1p-2 + 1_000 + 0o17 + 2.5e3i
	go func() { defer recover() }()
	select { case <-c: fallthrough default: }
	return // tail
}
