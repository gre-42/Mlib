#!/usr/bin/env python3
from argparse import ArgumentParser
from geography import meters_2_latitude_longitude_mapping
import numpy as np


def main(args):
    m = meters_2_latitude_longitude_mapping(args.center_lat, args.center_lon)
    g = np.array([args.center_lat, args.center_lon])
    print(m.transformed(g - [0, args.radius])[0])
    print(m.transformed(g + [0, args.radius])[0])
    print(m.transformed(g - [args.radius, 0])[1])
    print(m.transformed(g + [args.radius, 0])[1])


if __name__ == '__main__':
    parser = ArgumentParser()
    parser.add_argument('--center_lat', type=float, required=True)
    parser.add_argument('--center_lon', type=float, required=True)
    parser.add_argument('--radius', type=float, required=True)
    args = parser.parse_args()
    main(args)
