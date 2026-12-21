#!/bin/bash
input_images=("1" "2" "3" "4" "5" "6" "7")
run=5
outputstyle="output"
for img in "${input_images[@]}"; do
    total_s1=0.0
    total_s2=0.0
    total_s3=0.0
    echo "Currently Image ${img} is executing"
    for ((i=1;i<=run;i++)); do
        output="${outputstyle}_${img}_run${i}"
        ./a.out ../images/${img}.ppm ../images/${output}.ppm > temp.txt
        s1_time=$(grep "\[S1\]" temp.txt | awk '{print $(NF-1)}')
        s2_time=$(grep "\[S2\]" temp.txt | awk '{print $(NF-1)}')
        s3_time=$(grep "\[S3\]" temp.txt | awk '{print $(NF-1)}')

        total_s1=$(echo "$total_s1 + $s1_time" | bc)
        total_s2=$(echo "$total_s2 + $s2_time" | bc)
        total_s3=$(echo "$total_s3 + $s3_time" | bc)

    done
    avg_s1=$(echo "scale=5; $total_s1 / $run" | bc)
    avg_s2=$(echo "scale=5; $total_s2 / $run" | bc)
    avg_s3=$(echo "scale=5; $total_s3 / $run" | bc)

    echo "S1_smoothen: $avg_s1 ms"
    echo "S2_find_details: $avg_s2 ms"
    echo "S3_sharpen: $avg_s3 ms"
    echo 
    echo
    echo

done

rm temp.txt