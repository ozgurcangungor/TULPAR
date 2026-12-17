# RSD identifier mapping

The RSD restates the requirements of the DSD of 11 December 2026 with new area codes (ARC, COM, KEY, EVS, FUS, SAS, MSN, HTL, LSC, EXP, VIS, IFC, PRF), numbered from 01. No identifier of the earlier RSD is used in the RSD, and none will be reused. This file links every requirement identifier of the earlier RSD (git tag `rsd-v1.1`, called v1.1 below) to the Jira issue that tracks it and to the RSD requirement groups that now carry its obligation.

The mapping is at group level. An RSD group is the place where the continuing part of an old obligation is now stated; it does not mean that the old and the new text are equivalent, and no check verified against v1.1 counts until it passes against the current RSD text (RSD Section 5.6).

**Dispositions.**

| Disposition | Meaning |
|---|---|
| Continued, text changed | The obligation continues in the listed groups with new text, values or acceptance criteria |
| Continued, verify again | The obligation continues; work done against v1.1 must be verified again against the RSD |
| Remapped | The behavior continues unchanged in substance under the listed groups |
| Split | Part of the obligation continues in the listed groups; the rest is withdrawn |
| Withdrawn | The obligation is outside the scope of the RSD (RSD Section 6.5) |
| Withdrawn, closed work kept as history | As Withdrawn; the completed work stays closed and does not count for the RSD |
| Kept | A process or repository rule outside the requirement set |

**Summary.** 327 v1.1 identifiers: 161 continued, text changed, 112 withdrawn, 19 remapped, 15 split, 13 continued, verify again, 5 withdrawn, closed work kept as history, 2 kept.

| v1.1 identifier | Jira | Disposition | RSD groups |
|---|---|---|---|
| RSD-ORG-01 | TULPAR-33 | Continued, text changed | RSD-EXP-03, RSD-KEY-02 |
| RSD-ORG-01a | TULPAR-171 | Continued, verify again | RSD-EXP-03, RSD-KEY-02 |
| RSD-ORG-01b | TULPAR-172 | Continued, verify again | RSD-EXP-03, RSD-KEY-02 |
| RSD-ORG-01c | TULPAR-173 | Withdrawn, closed work kept as history | — |
| RSD-ORG-01d | TULPAR-174 | Withdrawn | — |
| RSD-ORG-02 | TULPAR-34 | Continued, text changed | RSD-MSN-07, RSD-MSN-11, RSD-MSN-12 |
| RSD-ORG-02a | TULPAR-175 | Remapped | RSD-KEY-02 |
| RSD-ORG-02b | TULPAR-176 | Continued, text changed | RSD-MSN-11 |
| RSD-ORG-03 | TULPAR-35 | Continued, text changed | RSD-ARC-04, RSD-SAS-13, RSD-KEY-10 |
| RSD-ORG-03a | TULPAR-177 | Continued, text changed | RSD-ARC-04, RSD-HTL-15 |
| RSD-ORG-03c | TULPAR-179 | Continued, text changed | RSD-EVS-11, RSD-SAS-13 |
| RSD-ORG-03d | TULPAR-180 | Withdrawn | — |
| RSD-ORG-04 | TULPAR-91 | Continued, text changed | RSD-COM-08, RSD-MSN-04 |
| RSD-ORG-05 | TULPAR-36 | Continued, text changed | RSD-KEY-02, RSD-KEY-09 |
| RSD-ORG-05a | TULPAR-181 | Continued, text changed | RSD-KEY-02 |
| RSD-ORG-05b | TULPAR-182 | Withdrawn | — |
| RSD-ORG-05c | TULPAR-183 | Continued, text changed | RSD-KEY-02 |
| RSD-MIS-01 | TULPAR-37 | Withdrawn | — |
| RSD-MIS-01a | TULPAR-184 | Withdrawn | — |
| RSD-MIS-01b | TULPAR-185 | Withdrawn | — |
| RSD-MIS-01c | TULPAR-186 | Withdrawn | — |
| RSD-MIS-01d | TULPAR-187 | Withdrawn | — |
| RSD-MIS-01e | TULPAR-188 | Withdrawn | — |
| RSD-MIS-01f | TULPAR-189 | Withdrawn | — |
| RSD-MIS-01g | TULPAR-190 | Withdrawn | — |
| RSD-MIS-01h | TULPAR-191 | Withdrawn | — |
| RSD-MIS-02 | TULPAR-38 | Continued, text changed | RSD-MSN-07, RSD-MSN-08, RSD-MSN-09 |
| RSD-MIS-02a | TULPAR-192 | Remapped | RSD-MSN-08 |
| RSD-MIS-02b | TULPAR-193 | Continued, text changed | RSD-MSN-08 |
| RSD-MIS-03 | TULPAR-39 | Split | RSD-FUS-11, RSD-FUS-12, RSD-FUS-13, RSD-FUS-14, RSD-MSN-08 |
| RSD-MIS-03a | TULPAR-194 | Continued, text changed | RSD-FUS-11, RSD-FUS-14 |
| RSD-MIS-03b | TULPAR-195 | Continued, text changed | RSD-FUS-11, RSD-FUS-14 |
| RSD-MIS-03c | TULPAR-196 | Withdrawn | — |
| RSD-MIS-03d | TULPAR-197 | Withdrawn | — |
| RSD-MIS-03e | TULPAR-198 | Withdrawn | — |
| RSD-MIS-03f | TULPAR-199 | Withdrawn | — |
| RSD-MIS-03g | TULPAR-200 | Continued, text changed | RSD-MSN-08, RSD-MSN-09 |
| RSD-MIS-03h | TULPAR-201 | Continued, text changed | RSD-MSN-08, RSD-MSN-09 |
| RSD-MIS-03i | TULPAR-202 | Continued, text changed | RSD-MSN-07, RSD-MSN-10 |
| RSD-MIS-03j | TULPAR-203 | Continued, text changed | RSD-MSN-07, RSD-MSN-10 |
| RSD-MIS-03k | TULPAR-204 | Continued, text changed | RSD-FUS-12, RSD-FUS-13 |
| RSD-MIS-03l | TULPAR-205 | Continued, text changed | RSD-FUS-12, RSD-FUS-13 |
| RSD-MIS-03m | TULPAR-206 | Continued, text changed | RSD-FUS-12, RSD-FUS-13 |
| RSD-NET-06 | TULPAR-40 | Withdrawn | — |
| RSD-NET-06a | TULPAR-207 | Withdrawn | — |
| RSD-NET-06b | TULPAR-208 | Withdrawn | — |
| RSD-NET-06c | TULPAR-209 | Withdrawn | — |
| RSD-NET-06d | TULPAR-210 | Withdrawn | — |
| RSD-MIS-04 | TULPAR-41 | Continued, text changed | RSD-EXP-15, RSD-PRF-03 |
| RSD-MIS-04a | TULPAR-211 | Continued, text changed | RSD-EXP-15, RSD-EVS-13 |
| RSD-MIS-04b | TULPAR-212 | Kept | — |
| RSD-MIS-04c | TULPAR-213 | Continued, text changed | RSD-EXP-15, RSD-EVS-13 |
| RSD-EVD-01 | TULPAR-42 | Continued, text changed | RSD-EVS-05, RSD-EVS-06, RSD-EVS-07 |
| RSD-EVD-01a | TULPAR-214 | Continued, text changed | RSD-EVS-05, RSD-EVS-07 |
| RSD-EVD-01b | TULPAR-215 | Remapped | RSD-EVS-05 |
| RSD-EVD-01c | TULPAR-216 | Continued, text changed | RSD-EVS-06 |
| RSD-EVD-01d | TULPAR-217 | Continued, text changed | RSD-EVS-06 |
| RSD-EVD-01e | TULPAR-218 | Continued, text changed | RSD-EVS-05, RSD-EVS-07 |
| RSD-EVD-01f | TULPAR-219 | Continued, text changed | RSD-EVS-05, RSD-EVS-07 |
| RSD-EVD-01g | TULPAR-220 | Continued, text changed | RSD-EVS-05, RSD-EVS-07 |
| RSD-EVD-02 | TULPAR-43 | Continued, text changed | RSD-EVS-04, RSD-EVS-08 |
| RSD-EVD-02a | TULPAR-221 | Continued, text changed | RSD-EVS-04 |
| RSD-EVD-02b | TULPAR-222 | Remapped | RSD-EVS-08 |
| RSD-EVD-03 | TULPAR-44 | Continued, text changed | RSD-EVS-12, RSD-ARC-05 |
| RSD-EVD-03a | TULPAR-223 | Continued, text changed | RSD-EVS-12, RSD-ARC-05 |
| RSD-EVD-03b | TULPAR-224 | Continued, text changed | RSD-EVS-12, RSD-ARC-05 |
| RSD-EVD-03c | TULPAR-225 | Continued, text changed | RSD-EVS-12, RSD-ARC-05 |
| RSD-EVD-03d | TULPAR-226 | Remapped | RSD-ARC-04 |
| RSD-EVD-05 | TULPAR-45 | Continued, text changed | RSD-EVS-02, RSD-EVS-10, RSD-EVS-14 |
| RSD-EVD-05a | TULPAR-227 | Withdrawn | — |
| RSD-EVD-05b | TULPAR-228 | Withdrawn | — |
| RSD-EVD-05c | TULPAR-229 | Withdrawn | — |
| RSD-EVD-05d | TULPAR-230 | Continued, text changed | RSD-EVS-10, RSD-EVS-14 |
| RSD-EVD-05e | TULPAR-231 | Continued, text changed | RSD-EVS-10, RSD-EVS-14 |
| RSD-EVD-05f | TULPAR-232 | Continued, text changed | RSD-EVS-10, RSD-EVS-14 |
| RSD-EVD-05g | TULPAR-233 | Continued, text changed | RSD-EVS-10, RSD-EVS-14 |
| RSD-OBS-01 | TULPAR-46 | Split | RSD-FUS-02, RSD-FUS-04, RSD-FUS-07, RSD-FUS-08 |
| RSD-OBS-01a | TULPAR-234 | Continued, text changed | RSD-FUS-02, RSD-FUS-04, RSD-FUS-05 |
| RSD-OBS-01b | TULPAR-235 | Continued, text changed | RSD-FUS-02, RSD-FUS-04, RSD-FUS-05 |
| RSD-OBS-01c | TULPAR-236 | Continued, text changed | RSD-FUS-02, RSD-FUS-04, RSD-FUS-05 |
| RSD-OBS-01d | TULPAR-237 | Continued, text changed | RSD-FUS-07, RSD-FUS-08 |
| RSD-OBS-01e | TULPAR-238 | Continued, text changed | RSD-FUS-07, RSD-FUS-08 |
| RSD-OBS-01f | TULPAR-239 | Continued, text changed | RSD-FUS-06 |
| RSD-OBS-01g | TULPAR-240 | Continued, text changed | RSD-FUS-10 |
| RSD-OBS-02 | TULPAR-47 | Continued, text changed | RSD-FUS-08 |
| RSD-OBS-02a | TULPAR-241 | Remapped | RSD-FUS-08 |
| RSD-OBS-02b | TULPAR-242 | Remapped | RSD-FUS-08 |
| RSD-OBS-03 | TULPAR-48 | Continued, text changed | RSD-FUS-03, RSD-FUS-06 |
| RSD-OBS-03a | TULPAR-243 | Withdrawn | — |
| RSD-OBS-03b | TULPAR-244 | Continued, text changed | RSD-FUS-03, RSD-IFC-04 |
| RSD-OBS-03c | TULPAR-245 | Withdrawn | — |
| RSD-OBS-03d | TULPAR-246 | Continued, text changed | RSD-FUS-03, RSD-IFC-04 |
| RSD-OBS-04 | TULPAR-49 | Withdrawn | — |
| RSD-OBS-04a | TULPAR-247 | Withdrawn | — |
| RSD-OBS-04b | TULPAR-248 | Withdrawn | — |
| RSD-EVD-04 | TULPAR-50 | Split | RSD-COM-11, RSD-PRF-03 |
| RSD-EVD-04a | TULPAR-249 | Withdrawn | — |
| RSD-EVD-04b | TULPAR-250 | Withdrawn | — |
| RSD-EVD-04c | TULPAR-251 | Continued, text changed | RSD-COM-11 |
| RSD-EVD-04d | TULPAR-252 | Withdrawn | — |
| RSD-EVD-06 | TULPAR-51 | Continued, text changed | RSD-COM-11, RSD-EVS-06 |
| RSD-EVD-06a | TULPAR-253 | Continued, text changed | RSD-COM-11 |
| RSD-EVD-06b | TULPAR-254 | Continued, text changed | RSD-COM-11 |
| RSD-EVD-06c | TULPAR-255 | Continued, text changed | RSD-COM-11 |
| RSD-NET-01 | TULPAR-52 | Continued, text changed | RSD-COM-01, RSD-COM-02, RSD-COM-03 |
| RSD-NET-01a | TULPAR-256 | Continued, verify again | RSD-COM-01 |
| RSD-NET-01b | TULPAR-257 | Continued, verify again | RSD-COM-01 |
| RSD-NET-01c | TULPAR-258 | Continued, verify again | RSD-COM-02 |
| RSD-NET-01d | TULPAR-259 | Continued, text changed | RSD-COM-05, RSD-KEY-05 |
| RSD-NET-01e | TULPAR-260 | Continued, verify again | RSD-COM-06 |
| RSD-NET-01f | TULPAR-261 | Continued, text changed | RSD-COM-03 |
| RSD-NET-02 | TULPAR-53 | Continued, text changed | RSD-COM-08, RSD-COM-09 |
| RSD-NET-02a | TULPAR-262 | Withdrawn | — |
| RSD-NET-02b | TULPAR-263 | Continued, text changed | RSD-COM-08, RSD-COM-09 |
| RSD-NET-02c | TULPAR-264 | Withdrawn | — |
| RSD-NET-02d | TULPAR-265 | Withdrawn | — |
| RSD-NET-02e | TULPAR-266 | Withdrawn, closed work kept as history | — |
| RSD-NET-03 | TULPAR-54 | Continued, text changed | RSD-COM-10, RSD-COM-09 |
| RSD-NET-03a | TULPAR-267 | Continued, verify again | RSD-COM-09, RSD-COM-10 |
| RSD-NET-03b | TULPAR-268 | Remapped | RSD-COM-10 |
| RSD-NET-03c | TULPAR-269 | Withdrawn | — |
| RSD-NET-04 | TULPAR-55 | Withdrawn | — |
| RSD-NET-04a | TULPAR-270 | Withdrawn | — |
| RSD-NET-04b | TULPAR-271 | Withdrawn | — |
| RSD-NET-04c | TULPAR-272 | Withdrawn | — |
| RSD-NET-04d | TULPAR-273 | Withdrawn | — |
| RSD-NET-05 | TULPAR-56 | Split | RSD-COM-05, RSD-COM-06, RSD-HTL-14 |
| RSD-NET-05a | TULPAR-274 | Continued, text changed | RSD-COM-05, RSD-COM-06, RSD-HTL-14 |
| RSD-NET-05b | TULPAR-275 | Continued, text changed | RSD-COM-05, RSD-COM-06, RSD-HTL-14 |
| RSD-NET-05c | TULPAR-276 | Continued, verify again | RSD-COM-05, RSD-HTL-08 |
| RSD-NET-05d | TULPAR-277 | Remapped | RSD-COM-10 |
| RSD-NET-05e | TULPAR-278 | Continued, text changed | RSD-KEY-03, RSD-KEY-04 |
| RSD-NET-05f | TULPAR-279 | Continued, verify again | RSD-COM-04 |
| RSD-CRY-01 | TULPAR-57 | Continued, text changed | RSD-KEY-01, RSD-KEY-03, RSD-KEY-04, RSD-KEY-05, RSD-KEY-06 |
| RSD-CRY-01a | TULPAR-280 | Continued, text changed | RSD-KEY-03 |
| RSD-CRY-01b | TULPAR-281 | Continued, text changed | RSD-KEY-06, RSD-EVS-05 |
| RSD-CRY-01c | TULPAR-282 | Continued, verify again | RSD-KEY-01, RSD-KEY-04, RSD-KEY-05 |
| RSD-CRY-01d | TULPAR-283 | Continued, verify again | RSD-KEY-01, RSD-KEY-04, RSD-KEY-05 |
| RSD-CRY-01e | TULPAR-284 | Remapped | RSD-KEY-01, RSD-KEY-06 |
| RSD-CRY-01f | TULPAR-285 | Remapped | RSD-KEY-01, RSD-KEY-06 |
| RSD-CRY-01g | TULPAR-286 | Continued, text changed | RSD-KEY-04 |
| RSD-CRY-02 | TULPAR-58 | Continued, text changed | RSD-KEY-02, RSD-KEY-06, RSD-KEY-12 |
| RSD-CRY-02a | TULPAR-287 | Remapped | RSD-KEY-12 |
| RSD-CRY-02b | TULPAR-288 | Continued, text changed | RSD-KEY-06 |
| RSD-CRY-02c | TULPAR-289 | Withdrawn | — |
| RSD-CRY-02d | TULPAR-290 | Continued, text changed | RSD-IFC-03, RSD-EVS-05 |
| RSD-CRY-02e | TULPAR-291 | Continued, text changed | RSD-IFC-03, RSD-EVS-05 |
| RSD-CRY-03 | TULPAR-59 | Withdrawn | — |
| RSD-CRY-03a | TULPAR-292 | Withdrawn | — |
| RSD-CRY-03b | TULPAR-293 | Withdrawn | — |
| RSD-CRY-03c | TULPAR-294 | Withdrawn | — |
| RSD-CRY-03d | TULPAR-295 | Withdrawn | — |
| RSD-CRY-03e | TULPAR-296 | Withdrawn | — |
| RSD-CRY-03f | TULPAR-297 | Withdrawn | — |
| RSD-CRY-03g | TULPAR-298 | Withdrawn | — |
| RSD-CRY-03h | TULPAR-299 | Withdrawn | — |
| RSD-CRY-03i | TULPAR-300 | Withdrawn | — |
| RSD-CMC-04 | TULPAR-60 | Withdrawn | — |
| RSD-CMC-04a | TULPAR-301 | Withdrawn | — |
| RSD-CMC-04b | TULPAR-302 | Withdrawn | — |
| RSD-CMC-04c | TULPAR-303 | Withdrawn | — |
| RSD-CMC-04d | TULPAR-304 | Withdrawn | — |
| RSD-CMC-04e | TULPAR-305 | Withdrawn | — |
| RSD-SEC-01 | TULPAR-61 | Split | RSD-SAS-01, RSD-SAS-02, RSD-SAS-03, RSD-SAS-04, RSD-SAS-05 |
| RSD-SEC-01a | TULPAR-306 | Continued, text changed | RSD-SAS-02, RSD-SAS-03, RSD-SAS-05 |
| RSD-SEC-01b | TULPAR-307 | Continued, text changed | RSD-SAS-02, RSD-SAS-03, RSD-SAS-05 |
| RSD-SEC-01c | TULPAR-308 | Remapped | RSD-SAS-05 |
| RSD-SEC-01d | TULPAR-309 | Continued, text changed | RSD-SAS-04, RSD-SAS-13 |
| RSD-SEC-01e | TULPAR-310 | Continued, text changed | RSD-SAS-04, RSD-SAS-13 |
| RSD-SEC-01f | TULPAR-311 | Continued, text changed | RSD-VIS-06, RSD-VIS-08 |
| RSD-SEC-02 | TULPAR-62 | Continued, text changed | RSD-SAS-05, RSD-SAS-10, RSD-SAS-11, RSD-SAS-12 |
| RSD-SEC-02a | TULPAR-312 | Continued, text changed | RSD-SAS-05, RSD-SAS-12 |
| RSD-SEC-02b | TULPAR-313 | Continued, text changed | RSD-SAS-05, RSD-SAS-12 |
| RSD-SEC-02c | TULPAR-314 | Withdrawn | — |
| RSD-SEC-02d | TULPAR-315 | Withdrawn | — |
| RSD-SEC-02e | TULPAR-316 | Withdrawn | — |
| RSD-SEC-04 | TULPAR-63 | Continued, text changed | RSD-EVS-11, RSD-FUS-10 |
| RSD-SEC-04a | TULPAR-317 | Continued, text changed | RSD-EVS-11 |
| RSD-SEC-04b | TULPAR-318 | Continued, text changed | RSD-EVS-11 |
| RSD-SEC-04c | TULPAR-319 | Continued, text changed | RSD-FUS-10 |
| RSD-SEC-05 | TULPAR-64 | Withdrawn | — |
| RSD-SEC-05a | TULPAR-320 | Withdrawn | — |
| RSD-SEC-05b | TULPAR-321 | Withdrawn | — |
| RSD-SEC-05c | TULPAR-322 | Withdrawn | — |
| RSD-SEC-05d | TULPAR-323 | Withdrawn | — |
| RSD-SEC-05e | TULPAR-324 | Withdrawn | — |
| RSD-SEC-06 | TULPAR-65 | Continued, text changed | RSD-SAS-07, RSD-SAS-08, RSD-SAS-09, RSD-SAS-15 |
| RSD-SEC-06a | TULPAR-325 | Continued, text changed | RSD-SAS-07, RSD-SAS-15 |
| RSD-SEC-06b | TULPAR-326 | Continued, text changed | RSD-SAS-07, RSD-SAS-15 |
| RSD-SEC-06c | TULPAR-327 | Continued, text changed | RSD-SAS-07, RSD-SAS-15 |
| RSD-SEC-06d | TULPAR-328 | Continued, text changed | RSD-SAS-09, RSD-SAS-11 |
| RSD-SEC-06e | TULPAR-329 | Continued, text changed | RSD-SAS-09, RSD-SAS-11 |
| RSD-SEC-06f | TULPAR-330 | Continued, text changed | RSD-SAS-09, RSD-SAS-11 |
| RSD-SEC-06g | TULPAR-331 | Remapped | RSD-SAS-07, RSD-SAS-13 |
| RSD-SEC-06h | TULPAR-332 | Remapped | RSD-SAS-07, RSD-SAS-13 |
| RSD-CMC-01 | TULPAR-66 | Split | RSD-KEY-11, RSD-EVS-08, RSD-IFC-03 |
| RSD-CMC-01a | TULPAR-333 | Withdrawn | — |
| RSD-CMC-01b | TULPAR-334 | Continued, text changed | RSD-ARC-02, RSD-COM-03 |
| RSD-CMC-01c | TULPAR-335 | Continued, text changed | RSD-ARC-02, RSD-COM-03 |
| RSD-CMC-01d | TULPAR-336 | Withdrawn | — |
| RSD-CMC-01e | TULPAR-337 | Continued, text changed | RSD-KEY-11, RSD-EVS-05 |
| RSD-CMC-01f | TULPAR-338 | Continued, text changed | RSD-KEY-11, RSD-EVS-05 |
| RSD-CMC-01g | TULPAR-339 | Withdrawn | — |
| RSD-CMC-02 | TULPAR-67 | Continued, text changed | RSD-SAS-04, RSD-EVS-05, RSD-EXP-08 |
| RSD-CMC-02a | TULPAR-340 | Continued, text changed | RSD-SAS-04, RSD-EVS-05, RSD-IFC-03 |
| RSD-CMC-02b | TULPAR-341 | Continued, text changed | RSD-SAS-04, RSD-EVS-05, RSD-IFC-03 |
| RSD-CMC-02c | TULPAR-342 | Continued, text changed | RSD-SAS-04, RSD-EVS-05, RSD-IFC-03 |
| RSD-CMC-05 | TULPAR-68 | Withdrawn | — |
| RSD-CMC-05a | TULPAR-343 | Withdrawn | — |
| RSD-CMC-05b | TULPAR-344 | Withdrawn | — |
| RSD-CMC-05c | TULPAR-345 | Withdrawn | — |
| RSD-CMC-05d | TULPAR-346 | Withdrawn | — |
| RSD-CMC-05e | TULPAR-347 | Withdrawn | — |
| RSD-CMC-06 | TULPAR-69 | Withdrawn | — |
| RSD-CMC-06a | TULPAR-348 | Withdrawn | — |
| RSD-CMC-06b | TULPAR-349 | Withdrawn | — |
| RSD-CMC-07 | TULPAR-70 | Withdrawn | — |
| RSD-CMC-07a | TULPAR-350 | Split | RSD-KEY-08, RSD-HTL-08, RSD-HTL-11 |
| RSD-CMC-07b | TULPAR-351 | Split | RSD-KEY-08, RSD-HTL-08, RSD-HTL-11 |
| RSD-CMC-07c | TULPAR-352 | Split | RSD-KEY-08, RSD-HTL-08, RSD-HTL-11 |
| RSD-SAF-01 | TULPAR-71 | Continued, text changed | RSD-LSC-01, RSD-LSC-03, RSD-MSN-05 |
| RSD-SAF-01a | TULPAR-353 | Remapped | RSD-LSC-03 |
| RSD-SAF-01b | TULPAR-354 | Continued, text changed | RSD-LSC-03, RSD-ARC-02 |
| RSD-SAF-01c | TULPAR-355 | Continued, text changed | RSD-LSC-01, RSD-MSN-05 |
| RSD-SAF-01d | TULPAR-356 | Continued, text changed | RSD-LSC-01, RSD-MSN-05 |
| RSD-SAF-01e | TULPAR-357 | Withdrawn | — |
| RSD-SAF-01f | TULPAR-358 | Withdrawn | — |
| RSD-SAF-03 | TULPAR-72 | Split | RSD-LSC-02 |
| RSD-SAF-03a | TULPAR-359 | Withdrawn | — |
| RSD-SAF-03b | TULPAR-360 | Withdrawn | — |
| RSD-SAF-03c | TULPAR-361 | Continued, text changed | RSD-LSC-02 |
| RSD-SAF-03d | TULPAR-362 | Withdrawn | — |
| RSD-SAF-03e | TULPAR-363 | Withdrawn | — |
| RSD-SAF-03f | TULPAR-364 | Withdrawn | — |
| RSD-SAF-03g | TULPAR-365 | Withdrawn | — |
| RSD-SAF-03h | TULPAR-366 | Withdrawn | — |
| RSD-SAF-03i | TULPAR-367 | Withdrawn | — |
| RSD-SAF-03j | TULPAR-368 | Withdrawn | — |
| RSD-SAF-03k | TULPAR-369 | Withdrawn | — |
| RSD-SAF-03l | TULPAR-370 | Withdrawn | — |
| RSD-JAM-01 | TULPAR-73 | Withdrawn | — |
| RSD-JAM-01a | TULPAR-371 | Withdrawn | — |
| RSD-JAM-01b | TULPAR-372 | Withdrawn | — |
| RSD-JAM-01c | TULPAR-373 | Withdrawn | — |
| RSD-JAM-01d | TULPAR-374 | Withdrawn | — |
| RSD-JAM-01e | TULPAR-375 | Withdrawn | — |
| RSD-JAM-01f | TULPAR-376 | Withdrawn | — |
| RSD-JAM-01g | TULPAR-377 | Withdrawn | — |
| RSD-JAM-02 | TULPAR-74 | Withdrawn | — |
| RSD-JAM-02a | TULPAR-378 | Withdrawn | — |
| RSD-JAM-02b | TULPAR-379 | Withdrawn | — |
| RSD-JAM-02c | TULPAR-380 | Withdrawn | — |
| RSD-JAM-02d | TULPAR-381 | Withdrawn | — |
| RSD-HOT-01 | TULPAR-75 | Split | RSD-HTL-03, RSD-HTL-04, RSD-HTL-05, RSD-HTL-06, RSD-HTL-07, RSD-HTL-08 |
| RSD-HOT-01a | TULPAR-382 | Remapped | RSD-HTL-08 |
| RSD-HOT-01b | TULPAR-383 | Remapped | RSD-HTL-08 |
| RSD-HOT-01c | TULPAR-384 | Continued, text changed | RSD-HTL-04, RSD-HTL-08 |
| RSD-HOT-01d | TULPAR-385 | Continued, text changed | RSD-HTL-04, RSD-HTL-08 |
| RSD-HOT-01e | TULPAR-386 | Continued, text changed | RSD-HTL-04, RSD-HTL-08 |
| RSD-HOT-01f | TULPAR-387 | Continued, text changed | RSD-HTL-04, RSD-HTL-08 |
| RSD-HOT-01g | TULPAR-388 | Continued, text changed | RSD-HTL-03, RSD-HTL-06 |
| RSD-HOT-01h | TULPAR-389 | Continued, text changed | RSD-HTL-03, RSD-HTL-06 |
| RSD-HOT-01i | TULPAR-390 | Continued, text changed | RSD-HTL-07, RSD-MSN-08 |
| RSD-HOT-01j | TULPAR-391 | Continued, text changed | RSD-MSN-13, RSD-HTL-03 |
| RSD-HOT-01k | TULPAR-392 | Continued, text changed | RSD-MSN-13, RSD-HTL-03 |
| RSD-HOT-01l | TULPAR-393 | Continued, text changed | RSD-MSN-13, RSD-HTL-03 |
| RSD-HOT-01m | TULPAR-394 | Continued, text changed | RSD-HTL-08, RSD-HTL-09 |
| RSD-HOT-02 | TULPAR-76 | Continued, text changed | RSD-HTL-01, RSD-HTL-02, RSD-KEY-08 |
| RSD-HOT-02a | TULPAR-395 | Continued, text changed | RSD-HTL-01 |
| RSD-HOT-02b | TULPAR-396 | Continued, text changed | RSD-KEY-08 |
| RSD-HOT-02c | TULPAR-397 | Continued, text changed | RSD-KEY-08 |
| RSD-HOT-02d | TULPAR-398 | Continued, text changed | RSD-EXP-16, RSD-KEY-03 |
| RSD-HOT-02e | TULPAR-399 | Continued, text changed | RSD-HTL-03, RSD-HTL-06 |
| RSD-HOT-02f | TULPAR-400 | Continued, text changed | RSD-HTL-07, RSD-MSN-08 |
| RSD-HOT-02g | TULPAR-401 | Continued, text changed | RSD-MSN-13, RSD-HTL-03 |
| RSD-HOT-02h | TULPAR-402 | Continued, text changed | RSD-KEY-06, RSD-SAS-04 |
| RSD-HOT-06 | TULPAR-77 | Continued, text changed | RSD-KEY-08, RSD-HTL-08 |
| RSD-HOT-03 | TULPAR-78 | Continued, text changed | RSD-HTL-10, RSD-HTL-11 |
| RSD-HOT-03a | TULPAR-411 | Continued, text changed | RSD-HTL-10 |
| RSD-HOT-03b | TULPAR-412 | Continued, text changed | RSD-HTL-10 |
| RSD-HOT-03c | TULPAR-413 | Continued, text changed | RSD-HTL-10 |
| RSD-HOT-03d | TULPAR-414 | Continued, text changed | RSD-HTL-11, RSD-HTL-10 |
| RSD-HOT-03e | TULPAR-415 | Continued, text changed | RSD-HTL-11, RSD-HTL-10 |
| RSD-HOT-03f | TULPAR-416 | Continued, text changed | RSD-HTL-11, RSD-HTL-10 |
| RSD-HOT-03g | TULPAR-417 | Continued, text changed | RSD-HTL-11, RSD-HTL-10 |
| RSD-HOT-04 | TULPAR-79 | Continued, text changed | RSD-HTL-12 |
| RSD-HOT-05 | TULPAR-80 | Split | RSD-HTL-09, RSD-HTL-14, RSD-COM-05 |
| RSD-HOT-08 | TULPAR-81 | Continued, text changed | RSD-HTL-13, RSD-HTL-14 |
| RSD-SEC-03 | TULPAR-82 | Continued, text changed | RSD-ARC-06, RSD-SAS-14 |
| RSD-SEC-03a | TULPAR-444 | Continued, text changed | RSD-ARC-06, RSD-IFC-05 |
| RSD-SEC-03b | TULPAR-445 | Remapped | RSD-ARC-06 |
| RSD-SAF-02 | TULPAR-83 | Continued, text changed | RSD-LSC-03, RSD-ARC-02 |
| RSD-SAF-02a | TULPAR-446 | Continued, text changed | RSD-LSC-03, RSD-ARC-02 |
| RSD-SAF-02b | TULPAR-447 | Continued, text changed | RSD-LSC-01, RSD-LSC-03 |
| RSD-SAF-02c | TULPAR-448 | Continued, text changed | RSD-LSC-03, RSD-ARC-02 |
| RSD-SAF-02d | TULPAR-449 | Withdrawn | — |
| RSD-SAF-02e | TULPAR-450 | Withdrawn | — |
| RSD-SAF-02f | TULPAR-451 | Continued, text changed | RSD-LSC-03, RSD-ARC-02 |
| RSD-HOT-07 | TULPAR-84 | Continued, text changed | RSD-HTL-13, RSD-COM-10 |
| RSD-SIM-03 | TULPAR-85 | Split | RSD-VIS-01, RSD-VIS-02, RSD-VIS-06, RSD-VIS-07, RSD-VIS-08 |
| RSD-SIM-03a | TULPAR-455 | Continued, text changed | RSD-VIS-06, RSD-VIS-07, RSD-VIS-08 |
| RSD-SIM-03b | TULPAR-456 | Continued, text changed | RSD-VIS-06, RSD-VIS-07, RSD-VIS-08 |
| RSD-SIM-03c | TULPAR-457 | Withdrawn, closed work kept as history | — |
| RSD-SIM-03d | TULPAR-458 | Withdrawn, closed work kept as history | — |
| RSD-SIM-03f | TULPAR-460 | Withdrawn, closed work kept as history | — |
| RSD-SIM-03g | TULPAR-461 | Kept | — |
| RSD-SIM-01 | TULPAR-86 | Split | RSD-EXP-10, RSD-EXP-11, RSD-PRF-01 |
| RSD-SIM-01a | TULPAR-462 | Continued, text changed | RSD-PRF-01 |
| RSD-SIM-01b | TULPAR-463 | Continued, text changed | RSD-PRF-01 |
| RSD-SIM-01c | TULPAR-464 | Split | RSD-EXP-10, RSD-KEY-07 |
| RSD-SIM-01d | TULPAR-465 | Continued, verify again | RSD-EXP-10, RSD-EXP-11 |
| RSD-SIM-02 | TULPAR-87 | Continued, text changed | RSD-EXP-17, RSD-EXP-15 |
| RSD-SIM-02a | TULPAR-466 | Continued, verify again | RSD-EXP-17, RSD-EXP-15 |
| RSD-SIM-02b | TULPAR-467 | Continued, text changed | RSD-EXP-15, RSD-EXP-17 |
| RSD-SIM-04 | TULPAR-88 | Continued, text changed | RSD-EXP-19, RSD-ARC-06 |
| RSD-SIM-04a | TULPAR-468 | Continued, text changed | RSD-EXP-19, RSD-EXP-11 |
| RSD-SIM-04b | TULPAR-469 | Continued, text changed | RSD-EXP-19, RSD-EXP-11 |
| RSD-SIM-04c | TULPAR-470 | Continued, text changed | RSD-EXP-19, RSD-EXP-11 |
| RSD-SIM-05 | TULPAR-89 | Continued, text changed | RSD-PRF-03, RSD-EXP-11 |
| RSD-SIM-05a | TULPAR-471 | Withdrawn | — |
| RSD-SIM-05b | TULPAR-472 | Withdrawn | — |
| RSD-SIM-05c | TULPAR-473 | Withdrawn | — |
| RSD-SIM-05d | TULPAR-474 | Withdrawn | — |
| RSD-SIM-05e | TULPAR-475 | Continued, text changed | RSD-PRF-03 |
| RSD-SIM-06 | TULPAR-90 | Continued, text changed | RSD-EXP-03, RSD-PRF-03 |
| RSD-SIM-06a | TULPAR-476 | Continued, text changed | RSD-PRF-03 |
| RSD-SIM-06b | TULPAR-477 | Continued, text changed | RSD-PRF-03 |
