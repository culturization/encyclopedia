# encyclopedia

a tool for working with sets

syntax overview:
| expr        | explanation             |
| ----------- | ----------------------- |
| ;           | end of line             |
| A"          | declares new atomic set |
| A: B        | declares A              |
| A \| B      | set union               |
| A & B       | set intersection        |
| ~A          | set inversion           |
| ?A          | warn if A is empty      |
| !A          | warn if A is not empty  |

not done yet:
| expr        | explanation             |
| ----------- | ----------------------- |
| A.F: B      | define set mapping      |
| A.-F        | lower limit of set map  |
| A.+F        | upper limit of set map  |
| F^          | inverted F (B.F^: A)    |
| A**         | list of all atomic sets |
| A*& / A*\|  | list folding operations |