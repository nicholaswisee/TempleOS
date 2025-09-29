/* ISO C Standard: 7.16 Boolean type and values <stdbool.h> */

#ifndef _STDBOOL_H
#define _STDBOOL_H

#ifndef __cplusplus
#define bool _Bool
#define true 1
#define false 0
#else /* __cplusplus */
/* Supporting <stdbool.h> in C++ is a GCC extension. */
#endif

#define __bool_true_false_are_defined 1

#endif /* _STDBOOL_H */