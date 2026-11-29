
import numpy as np

deta_t = 1

Sigma = 1

F = np.array(
    [
        [1, deta_t, 0.5*pow(deta_t,2), 0, 0,      0],
        [0, 1,      deta_t,            0, 0,      0],
        [0, 0,      1,                 0, 0,      0],
        [0, 0,      0,                 1, deta_t, 0.5*pow(deta_t,2)],
        [0, 0,      0,                 0, 1,      deta_t],
        [0, 0,      0,                 0, 0,      1]
    ],
    dtype = float
)

Q = np.array(
    [
        [pow(deta_t,4)/4, pow(deta_t,3)/2, pow(deta_t,2)/2, 0, 0, 0],
        [pow(deta_t,3)/2, pow(deta_t,2), deta_t, 0, 0, 0],
        [pow(deta_t,2)/2, deta_t, 1, 0, 0, 0],
        [0, 0, 0, pow(deta_t,4)/4, pow(deta_t,3)/2, pow(deta_t,2)/2],
        [0, 0, 0, pow(deta_t,3)/2, pow(deta_t,2), deta_t],
        [0, 0, 0, pow(deta_t,2)/2, deta_t, 1]
    ]
)
Q = Q * pow(Sigma,2)

P_now = np.zeros((6,1))

P_next = F @ P_now @ np.transpose(F) + Q