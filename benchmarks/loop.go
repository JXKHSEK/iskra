package main

import "fmt"

func main() {
	var sum int64
	for i := int64(0); i < 10000000; i++ {
		sum = (sum + i) % 1000000007
	}
	fmt.Println(sum)
}
