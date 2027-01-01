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

#include "cobs.h"

void cobs_unstuff_init(struct cobs_unstuff *c, uint8_t *dst, int maxlen)
{
	c->dst = dst;
	c->maxlen = maxlen;
	c->len = 0;
	c->code = 0xff;
	c->this_block_left = 0;
}

int cobs_unstuff(struct cobs_unstuff *c, uint8_t d)
{
	int ret = 0;

	if (d != 0x00) {
		if (c->this_block_left > 0) {
			if (c->len < c->maxlen) {
				c->dst[c->len++] = d;
			}
			c->this_block_left--;
		} else {
			if (c->code != 0xff && c->len < c->maxlen) {
				c->dst[c->len++] = 0x00;
			}
			c->code = d;
			c->this_block_left = d - 1;
		}
	} else {
		if (c->this_block_left > 0 && c->len < c->maxlen) {
			/* Premature end of input, or COBS/R optimization. Assume latter. */
			c->dst[c->len++] = c->code;
		}
		ret = c->len;
		c->len = 0;
		c->code = 0xff;
		c->this_block_left = 0;
	}

	return ret;
}

int cobs_stuff(uint8_t *dst, unsigned dstlen, const uint8_t *src, unsigned srclen)
{
	unsigned len = 1;
	uint8_t *code = dst;
	uint8_t blocklen = 1;

	while (srclen-- > 0) {
		uint8_t srcbyte = *src++;
		if (srcbyte == 0x00) {
			*code = blocklen;
			code = dst + len++;
			blocklen = 1;
		} else {
			dst[len++] = srcbyte;
			blocklen++;
			if (blocklen == 0xff) {
				*code = blocklen;
				code = dst + len++;
				blocklen = 1;
			}
		}
	}
	*code = blocklen;
	dst[len++] = 0x00;

	return len;
}
