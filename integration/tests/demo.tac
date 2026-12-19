read x
L1:
%t1 = x > 0
ifz %t1 goto L2
%t2 = x == 1
ifz %t2 goto L3
write x
L3:
%t3 = x - 1
x = %t3
goto L1
L2:
