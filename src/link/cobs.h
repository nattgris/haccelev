/****************************************************************************
 * Copyright 2017 Unjo AB
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 ***************************************************************************/

#ifndef COBS_H
#define COBS_H

#include <stdint.h>

struct cobs_unstuff {
	uint8_t *dst;
	int maxlen;
	int len;
	uint8_t code;
	uint8_t this_block_left;
};

void cobs_unstuff_init(struct cobs_unstuff *c, uint8_t *dst, int maxlen);
int cobs_unstuff(struct cobs_unstuff *c, uint8_t d);
int cobs_stuff(uint8_t *dst, unsigned dstlen, const uint8_t *src, unsigned srclen);

#endif /* COBS_H */
