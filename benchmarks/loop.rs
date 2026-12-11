fn main() {
    let mut sum: i64 = 0;
    let mut i: i64 = 0;
    while i < 10000000 {
        sum = (sum + i) % 1000000007;
        i += 1;
    }
    println!("{}", sum);
}
