// counts the primes below 100 with a sieve -> 25
fn main() {
    let limit = 100;
    let i = 2;
    let count = 0;
    while (i < limit) {
        if (mem[i] == 0) {
            count = count + 1;
            let j = i * i;
            while (j < limit) {
                mem[j] = 1;
                j = j + i;
            }
        }
        i = i + 1;
    }
    return count;
}
